/* Copyright (c) 2019-2026 hors<horsicq@gmail.com>
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */
#include "xscriptcache.h"

#ifdef XSCRIPTCACHE_COMPILED
#include <QHash>
#include <QMutex>
#include <QRunnable>
#include <QThread>
#include <QThreadPool>
#include <QWaitCondition>
#include <atomic>

#include "xscriptcache_p.h"
#include "xscriptdebug.h"

namespace {
const qint32 g_nMaxThreads = 3;
const qint32 g_nMinScriptsForThreads = 64;
const uint g_nThreadStackSize = 8 * 1024 * 1024;  // The parser and the code generator recurse deeply

// The entry holds the text, so its address stands for its content.
struct KEY {
    const QChar *pText;
    qsizetype nSize;
    QString sFileName;

    bool operator==(const KEY &other) const
    {
        return (pText == other.pText) && (nSize == other.nSize) && (sFileName == other.sFileName);
    }
};

#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
size_t qHash(const KEY &key, size_t nSeed = 0)
{
    return qHashMulti(nSeed, quintptr(key.pText), key.nSize, key.sFileName);
}
#else
uint qHash(const KEY &key, uint nSeed = 0)
{
    return ::qHash(key.sFileName, ::qHash(quintptr(key.pText), nSeed) ^ uint(key.nSize));
}
#endif

struct ENTRY {
    enum STATUS {
        STATUS_NEW = 0,
        STATUS_COMPILING,
        STATUS_DONE
    };

    QString sText;
    QString sFileName;
    STATUS status = STATUS_NEW;
    XScriptUnit::UNIT unit;  // Null if the engine has to evaluate the text itself
};
}  // namespace

struct XScriptCache::Preparation::STATE {
    QList<QSharedPointer<ENTRY>> listEntries;
    std::atomic<qsizetype> nNext{0};
    std::atomic<bool> bStop{false};
};

struct XScriptCache::PRIVATE {
    QMutex mutex;
    QWaitCondition condition;
    QHash<KEY, QSharedPointer<ENTRY>> hashEntries;
    QThreadPool threadPool;  // The last member: it waits for its threads first

    QSharedPointer<ENTRY> entry(const QString &sText, const QString &sFileName)
    {
        QSharedPointer<ENTRY> &pEntry = hashEntries[KEY{sText.constData(), sText.size(), sFileName}];

        if (!pEntry) {
            pEntry = QSharedPointer<ENTRY>::create();
            pEntry->sText = sText;
            pEntry->sFileName = sFileName;
        }

        return pEntry;
    }

    // Compiles the entry unless another thread has or does; bWait: returns only when it is done.
    void compile(ENTRY *pEntry, bool bWait)
    {
        QMutexLocker locker(&mutex);

        if (pEntry->status == ENTRY::STATUS_NEW) {
            pEntry->status = ENTRY::STATUS_COMPILING;
            locker.unlock();
            XScriptUnit::UNIT unit = XScriptUnit::compile(pEntry->sText, pEntry->sFileName);
            locker.relock();
            pEntry->unit = unit;
            pEntry->status = ENTRY::STATUS_DONE;
            condition.wakeAll();
        }

        while (bWait && (pEntry->status != ENTRY::STATUS_DONE)) {
            condition.wait(&mutex);
        }
    }
};
#else
struct XScriptCache::Preparation::STATE {};
struct XScriptCache::PRIVATE {};
#endif

XScriptCache::Preparation::Preparation()
{
}

XScriptCache::Preparation::~Preparation()
{
#ifdef XSCRIPTCACHE_COMPILED
    if (m_pState) {
        m_pState->bStop = true;
    }
#endif
}

XScriptCache::XScriptCache() : d(new PRIVATE)
{
#ifdef XSCRIPTCACHE_COMPILED
    d->threadPool.setMaxThreadCount(qBound(1, QThread::idealThreadCount() - 1, g_nMaxThreads));
    d->threadPool.setStackSize(g_nThreadStackSize);
#elif (QT_VERSION >= QT_VERSION_CHECK(6, 8, 0))
    // See XScriptUnit::collectGarbageAtOnce(): the only way without Qt's private headers.
    if (!qEnvironmentVariableIsSet("QV4_GC_TIMELIMIT")) {
        qputenv("QV4_GC_TIMELIMIT", "0");
    }
#endif
}

XScriptCache::~XScriptCache()
{
}

bool XScriptCache::isCompiled()
{
#ifdef XSCRIPTCACHE_COMPILED
    return true;
#else
    return false;
#endif
}

XSCRIPTVALUE XScriptCache::evaluate(XSCRIPTENGINE *pEngine, const QString &sText, const QString &sFileName)
{
#ifdef XSCRIPTCACHE_COMPILED
    XScriptUnit::collectGarbageAtOnce(pEngine);

    if (!sText.isEmpty() && XScriptUnit::canRun(pEngine)) {
        d->mutex.lock();
        const QSharedPointer<ENTRY> pEntry = d->entry(sText, sFileName);
        d->mutex.unlock();

        d->compile(pEntry.data(), true);

        if (pEntry->unit) {
            return XScriptUnit::run(pEngine, pEntry->unit);
        }
    }
    XScriptDebug_scriptEvaluated(pEngine, sText, sFileName);
#endif
    return pEngine->evaluate(sText, sFileName);
}

void XScriptCache::prepare(Preparation *pPreparation, const QList<SCRIPT> &listScripts)
{
#ifdef XSCRIPTCACHE_COMPILED
    const QSharedPointer<Preparation::STATE> pState = QSharedPointer<Preparation::STATE>::create();
    {
        QMutexLocker locker(&(d->mutex));

        for (const SCRIPT &script : listScripts) {
            if (!script.sText.isEmpty()) {
                const QSharedPointer<ENTRY> pEntry = d->entry(script.sText, script.sFileName);

                if (pEntry->status == ENTRY::STATUS_NEW) {
                    pState->listEntries.append(pEntry);
                }
            }
        }
    }

    if ((pState->listEntries.count() < g_nMinScriptsForThreads) || (QThread::idealThreadCount() < 2)) {
        return;
    }

    pPreparation->m_pState = pState;
    PRIVATE *pPrivate = d.data();  // Outlives its thread pool

    for (int i = 0; i < d->threadPool.maxThreadCount(); i++) {
        d->threadPool.start([pState, pPrivate]() {
            while (!pState->bStop) {
                const qsizetype nIndex = pState->nNext++;

                if (nIndex >= pState->listEntries.count()) {
                    break;
                }

                pPrivate->compile(pState->listEntries.at(nIndex).data(), false);
            }
        });
    }
#else
    Q_UNUSED(pPreparation)
    Q_UNUSED(listScripts)
#endif
}

void XScriptCache::trim(qint32 nNumberOfScripts)
{
#ifdef XSCRIPTCACHE_COMPILED
    QMutexLocker locker(&(d->mutex));

    if (d->hashEntries.count() > (qsizetype)nNumberOfScripts * 2 + 256) {
        d->hashEntries.clear();
    }
#else
    Q_UNUSED(nNumberOfScripts)
#endif
}

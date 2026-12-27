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
#ifndef XSCRIPTCACHE_H
#define XSCRIPTCACHE_H

#include <QList>
#include <QSharedPointer>
#include <QString>

#include "xscriptengine.h"

// Compiled signatures, shared by the script engines of every scan.
//
// Each scan has its own engine, and QJSEngine::evaluate() compiles the whole text
// again every time, which used to take most of a scan. With XSCRIPTCACHE_COMPILED
// (see die_script.cmake) a text is compiled once. Without it evaluate() is just
// the engine's own evaluate(). All methods may be called from any thread.
class XScriptCache {
public:
    struct SCRIPT {
        QString sText;
        QString sFileName;
    };

    // Compiles scripts in the background for as long as it exists.
    class Preparation {
    public:
        Preparation();
        ~Preparation();

    private:
        friend class XScriptCache;
        Q_DISABLE_COPY(Preparation)
        struct STATE;
        QSharedPointer<STATE> m_pState;
    };

    XScriptCache();
    ~XScriptCache();

    static bool isCompiled();

    // The same result as pEngine->evaluate(sText, sFileName).
    XSCRIPTVALUE evaluate(XSCRIPTENGINE *pEngine, const QString &sText, const QString &sFileName);
    // Starts compiling the scripts that are not known yet, in this order.
    void prepare(Preparation *pPreparation, const QList<SCRIPT> &listScripts);
    // Forgets everything once far more texts are kept than a database of nNumberOfScripts needs, as after reloading it.
    void trim(qint32 nNumberOfScripts);

private:
    Q_DISABLE_COPY(XScriptCache)
    struct PRIVATE;
    QSharedPointer<PRIVATE> d;
};

#endif  // XSCRIPTCACHE_H

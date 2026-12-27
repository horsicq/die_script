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
#include "xscriptdebug.h"

#include <QtGlobal>

#ifdef XSCRIPTCACHE_COMPILED
#include "xscriptcache_p.h"
#if QT_CONFIG(qml_debug)
#define XSCRIPTDEBUG_COMPILED
#endif
#endif

#ifdef XSCRIPTDEBUG_COMPILED
#include <QElapsedTimer>
#include <QHash>
#include <QJSValueIterator>
#include <QMutex>
#include <QPointer>
#include <QRegularExpression>
#include <QSet>
#include <QVector>
#include <atomic>
#include <private/qv4context_p.h>
#include <private/qv4debugging_p.h>
#include <private/qv4function_p.h>
#include <private/qv4instr_moth_p.h>
#include <private/qv4internalclass_p.h>
#include <private/qv4string_p.h>

namespace {
const int g_nMaxFrames = 256;
const int g_nMaxValues = 2000;
const int g_nMaxText = 4096;
const int g_nIdleInterval = 50;  // msec

struct SCRIPT {
    QByteArray baName;
    QByteArray baText;
    QString sName;         // As in the settings of a breakpoint
    QString sUrl;          // As the engine knows it
    QSet<int> stStatement;  // Lines that follow a "debugger" statement
};

struct BREAKPOINT {
    int nId;
    QString sScript;
    QByteArray baScript;
    int nLine;
    bool bEnabled;
    QByteArray baCondition;
    int nIgnoreCount;
    int nHits;
};

#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
QV4::CppStackFrame *parentOf(QV4::CppStackFrame *pFrame)
{
    return pFrame->parentFrame();
}

QJSValue toValue(QV4::ExecutionEngine *, QV4::ReturnedValue value)
{
    return QJSValuePrivate::fromReturnedValue(value);
}

QString keyAt(QV4::ExecutionEngine *v4, QV4::Heap::InternalClass *pClass, uint nIndex)
{
    QV4::Scope scope(v4);
    QV4::ScopedValue key(scope, pClass->keyAt(nIndex));

    return key->toQStringNoThrow();
}
#else
QV4::CppStackFrame *parentOf(QV4::CppStackFrame *pFrame)
{
    return pFrame->parent;
}

QJSValue toValue(QV4::ExecutionEngine *v4, QV4::ReturnedValue value)
{
    return QJSValue(v4, value);
}

QString keyAt(QV4::ExecutionEngine *, QV4::Heap::InternalClass *pClass, uint nIndex)
{
    return pClass->keyAt(nIndex);
}
#endif

// The members of QV4::Script became private in Qt 6.
template <typename Script>
auto setModes(Script *pScript, bool bStrict, int) -> decltype(pScript->setStrictMode(bStrict))
{
    pScript->setStrictMode(bStrict);
    pScript->setInheritContext();
}

template <typename Script>
auto setModes(Script *pScript, bool bStrict, long) -> decltype(void(pScript->strictMode = bStrict))
{
    pScript->strictMode = bStrict;
    pScript->inheritContext = true;
}

// Inspection must neither see nor lose the exception the script is throwing.
class ExceptionGuard {
public:
    explicit ExceptionGuard(QV4::ExecutionEngine *v4) : m_pV4(v4), m_bHasException(v4->hasException)
    {
        m_value.set(v4, *(v4->exceptionValue));
        v4->hasException = false;
    }
    ~ExceptionGuard()
    {
        m_pV4->hasException = m_bHasException;
        *(m_pV4->exceptionValue) = m_value.value();
    }

private:
    QV4::ExecutionEngine *m_pV4;
    bool m_bHasException;
    QV4::PersistentValue m_value;
};

bool isCommentOrBlank(const QString &sLine)
{
    const QString sText = sLine.trimmed();

    return sText.isEmpty() || sText.startsWith(QLatin1String("//")) || sText.startsWith(QLatin1String("/*")) || sText.startsWith(QLatin1Char('*'));
}

// QJSEngine makes no command of "debugger", so the script stops at the line behind it.
QSet<int> findStatements(const QString &sText)
{
    QSet<int> stResult;

    if (sText.contains(QLatin1String("debugger"))) {
        const QRegularExpression regExp(QStringLiteral("^\\s*debugger\\s*(;\\s*(.*))?$"));
        const QStringList listLines = sText.split(QLatin1Char('\n'));

        for (int i = 0; i < listLines.count(); i++) {
            const QRegularExpressionMatch match = regExp.match(listLines.at(i).trimmed());

            if (match.hasMatch()) {
                int nLine = i;

                if (isCommentOrBlank(match.captured(2))) {
                    do {
                        nLine++;
                    } while ((nLine < listLines.count()) && isCommentOrBlank(listLines.at(nLine)));
                }

                stResult.insert(nLine + 1);
            }
        }
    }

    return stResult;
}

QString quoted(const QString &sText)
{
    QString sResult = QStringLiteral("\"");
    const int nSize = qMin((int)sText.size(), g_nMaxText);

    for (int i = 0; i < nSize; i++) {
        const ushort nChar = sText.at(i).unicode();

        if (nChar == '\n') {
            sResult += QLatin1String("\\n");
        } else if (nChar == '\r') {
            sResult += QLatin1String("\\r");
        } else if (nChar == '\t') {
            sResult += QLatin1String("\\t");
        } else if ((nChar == '"') || (nChar == '\\')) {
            sResult += QLatin1Char('\\');
            sResult += QChar(nChar);
        } else if ((nChar < 0x20) || ((nChar >= 0x7F) && (nChar < 0xA0))) {
            sResult += QString(QStringLiteral("\\x%1")).arg((int)nChar, 2, 16, QLatin1Char('0'));
        } else {
            sResult += QChar(nChar);
        }
    }

    sResult += (nSize < sText.size()) ? QStringLiteral("\"...") : QStringLiteral("\"");

    return sResult;
}

char *copyText(const QString &sText)
{
    return qstrdup(sText.toUtf8().constData());
}

class Bridge;
}  // namespace

struct XSCRIPTDEBUG {
    XSCRIPTDEBUG_CALLBACKS callbacks = {};
    mutable QRecursiveMutex mutex;  // Breakpoints, and v4 for a stop from another thread
    QPointer<QV4::Debugging::Debugger> pBridge;
    QV4::ExecutionEngine *v4 = nullptr;
    QList<SCRIPT> listScripts;
    QHash<QString, int> hashScripts;                                   // Url -> index
    QHash<QV4::ExecutableCompilationUnit *, int> hashUnits;             // The same, faster
    QList<QQmlRefPointer<QV4::ExecutableCompilationUnit>> listUnits;    // So that the addresses stay unique
    QList<BREAKPOINT> listBreakpoints;
    QSet<int> stBreakpointLines;
    QSet<QString> stGlobals;  // What was there before the scripts
    int nLastId = 0;
    int nHit = 0;
    bool bPauseOnException = false;
    std::atomic<bool> bPaused{false};
    bool bBusy = false;
    std::atomic<bool> bStopped{false};
    XSCRIPTDEBUG_REASON reason = XSCRIPTDEBUG_REASON_NONE;
    std::atomic<XSCRIPTDEBUG_COMMAND> command{XSCRIPTDEBUG_COMMAND_CONTINUE};
    int nStepDepth = 0;
    QString sRunTo;
    int nRunTo = 0;
    bool bNewScript = false;
    bool bEntered = false;           // A function was called, its variables do not exist yet
    bool bBreakpointEntered = false;  // It has a breakpoint at its first line
    QByteArray baException;
    // The last line that was seen
    QV4::CppStackFrame *pLastFrame = nullptr;
    int nLastLine = 0;
    int nLastPointer = 0;
    QElapsedTimer timerIdle;
    int nIdle = 0;
    QVector<QJSValue> listValues;
    QList<QByteArray> listTexts;

    int depth() const
    {
        int nResult = 0;

        for (QV4::CppStackFrame *pFrame = v4->currentStackFrame; pFrame; pFrame = parentOf(pFrame)) {
            nResult++;
        }

        return nResult;
    }

    QV4::CppStackFrame *frame(int nFrame) const
    {
        QV4::CppStackFrame *pResult = (bPaused && (nFrame >= 0)) ? v4->currentStackFrame : nullptr;

        while (pResult && nFrame) {
            pResult = parentOf(pResult);
            nFrame--;
        }

        return pResult;
    }

    int scriptOf(QV4::CppStackFrame *pFrame)
    {
        QV4::ExecutableCompilationUnit *pUnit = pFrame->v4Function ? unitOf(pFrame->v4Function) : nullptr;

        if (!pUnit) {
            return -1;
        }

        const auto it = hashUnits.constFind(pUnit);

        if (it != hashUnits.constEnd()) {
            return it.value();
        }

        const int nResult = hashScripts.value(pFrame->source(), -1);

        hashUnits.insert(pUnit, nResult);
        listUnits.append(QQmlRefPointer<QV4::ExecutableCompilationUnit>(pUnit));

        return nResult;
    }

    static QV4::ExecutableCompilationUnit *unitOf(QV4::Function *pFunction)
    {
        return pFunction->executableCompilationUnit();
    }

    const char *keep(const QString &sText)
    {
        listTexts.append(sText.toUtf8());

        return listTexts.last().constData();
    }

    void updateLines()
    {
        stBreakpointLines.clear();

        for (const BREAKPOINT &breakpoint : listBreakpoints) {
            if (breakpoint.bEnabled) {
                stBreakpointLines.insert(breakpoint.nLine);
            }
        }
    }

    BREAKPOINT *breakpoint(int nId)
    {
        for (BREAKPOINT &breakpoint : listBreakpoints) {
            if (breakpoint.nId == nId) {
                return &breakpoint;
            }
        }

        return nullptr;
    }

    void interrupt()
    {
        v4->isInterrupted.storeRelease(true);
    }

    void pause(XSCRIPTDEBUG_REASON newReason)
    {
        reason = newReason;
        command = XSCRIPTDEBUG_COMMAND_CONTINUE;
        nRunTo = 0;
        bNewScript = false;
        bPaused = true;
        bBusy = true;

        if (callbacks.pPaused) {
            callbacks.pPaused(this, callbacks.pUser);
        }

        bPaused = false;
        bBusy = false;
        listValues.clear();
        listTexts.clear();
        nStepDepth = v4 ? depth() : 0;
        timerIdle.restart();

        if (bStopped && v4) {
            interrupt();
        }
    }

    bool checkBreakpoints(int nScript, int nLine)
    {
        QMutexLocker locker(&mutex);

        if (!stBreakpointLines.contains(nLine) || (nScript < 0)) {
            return false;
        }

        for (int i = 0; i < listBreakpoints.count(); i++) {
            const BREAKPOINT breakpoint = listBreakpoints.at(i);

            if (!breakpoint.bEnabled || (breakpoint.nLine != nLine) || (breakpoint.sScript != listScripts.at(nScript).sName)) {
                continue;
            }

            if (!breakpoint.baCondition.isEmpty()) {
                bool bError = false;
                locker.unlock();  // It may take long or forever
                bPaused = bBusy = true;  // For frame()
                const QJSValue result = evaluate(0, QString::fromUtf8(breakpoint.baCondition), &bError);
                bPaused = bBusy = false;
                locker.relock();

                if (bStopped) {
                    return false;
                }

                // A condition that fails must not make the breakpoint silent.
                if (!bError && !result.toBool()) {
                    continue;
                }
            }

            BREAKPOINT *pHit = this->breakpoint(breakpoint.nId);

            if (!pHit) {
                continue;  // Removed meanwhile
            }

            pHit->nHits++;

            if (pHit->nIgnoreCount > 0) {
                pHit->nIgnoreCount--;
                continue;
            }

            nHit = pHit->nId;

            return true;
        }

        return false;
    }

    void line()
    {
        if (bBusy || !v4) {
            return;
        }

        if (bStopped) {
            interrupt();
            return;
        }

        if ((++nIdle & 0xFF) == 0) {
            if (!timerIdle.isValid() || timerIdle.hasExpired(g_nIdleInterval)) {
                bBusy = true;
                if (callbacks.pIdle) {
                    callbacks.pIdle(this, callbacks.pUser);
                }
                bBusy = false;
                timerIdle.restart();

                if (bStopped) {
                    interrupt();
                    return;
                }
            }
        }

        QV4::CppStackFrame *pFrame = v4->currentStackFrame;

        if (!pFrame || !pFrame->v4Function) {
            return;
        }

        const int nLine = qAbs(pFrame->lineNumber());
        const int nPointer = pFrame->instructionPointer;

        if (bEntered) {
            bEntered = false;

            if (pFrame->function() != QLatin1String("%entry")) {
                bBreakpointEntered = checkBreakpoints(scriptOf(pFrame), nLine);
                return;
            }
        }

        // The parts of one line have commands of their own; going back means a loop.
        const bool bSame = (pFrame == pLastFrame) && (nLine == nLastLine) && (nPointer > nLastPointer);

        pLastFrame = pFrame;
        nLastLine = nLine;
        nLastPointer = nPointer;

        if (bBreakpointEntered) {
            bBreakpointEntered = false;
            pause(XSCRIPTDEBUG_REASON_BREAKPOINT);
            return;
        }

        if (command == XSCRIPTDEBUG_COMMAND_PAUSE) {
            pause(XSCRIPTDEBUG_REASON_PAUSE);
            return;
        }

        if (bSame) {
            return;
        }

        const int nScript = scriptOf(pFrame);

        if (checkBreakpoints(nScript, nLine)) {
            pause(XSCRIPTDEBUG_REASON_BREAKPOINT);
        } else if ((nScript >= 0) && listScripts.at(nScript).stStatement.contains(nLine)) {
            pause(XSCRIPTDEBUG_REASON_STATEMENT);
        } else if (bNewScript && (command == XSCRIPTDEBUG_COMMAND_NEXT_SCRIPT)) {
            pause(XSCRIPTDEBUG_REASON_NEW_SCRIPT);
        } else if (nRunTo && (nRunTo == nLine) && (nScript >= 0) && (listScripts.at(nScript).sName == sRunTo)) {
            pause(XSCRIPTDEBUG_REASON_STEP);
        } else if ((command == XSCRIPTDEBUG_COMMAND_STEP_INTO) || ((command == XSCRIPTDEBUG_COMMAND_STEP_OVER) && (depth() <= nStepDepth)) ||
                   ((command == XSCRIPTDEBUG_COMMAND_STEP_OUT) && (depth() < nStepDepth))) {
            pause(XSCRIPTDEBUG_REASON_STEP);
        }
    }

    static int argumentCount(QV4::Moth::Instr::Type type)
    {
#define XSCRIPTDEBUG_COUNT_INSTRUCTION(name, nargs, ...) nargs
#define XSCRIPTDEBUG_CASE(I) \
    case QV4::Moth::Instr::Type::I: return INSTR_##I(XSCRIPTDEBUG_COUNT);
        switch (type) {
            FOR_EACH_MOTH_INSTR_ALL(XSCRIPTDEBUG_CASE)
            default: return -1;
        }
#undef XSCRIPTDEBUG_CASE
#undef XSCRIPTDEBUG_COUNT_INSTRUCTION
    }

    // "typeof name" of an unknown name throws a ReferenceError inside the engine and drops it at once: the rule never sees it.
    bool isTypeofOfUnknown(const QString &sException) const
    {
        typedef QV4::Moth::Instr Instr;

        const QV4::CppStackFrame *pFrame = v4->currentStackFrame;

        if (!pFrame->v4Function || !pFrame->v4Function->codeData || !sException.startsWith(QLatin1String("ReferenceError: "))) {
            return false;
        }

        // Each instruction which may really throw notes where it is, "typeof" does not. So it stands somewhere after the noted one, before the next
        // Debug (one opens every line).
        const auto pUnit = pFrame->v4Function->executableCompilationUnit();
        const char *pCode = pFrame->v4Function->codeData;
        const int nCodeSize = int(pFrame->v4Function->compiledFunction->codeSize);
        int nOffset = pFrame->instructionPointer;

        while ((nOffset >= 0) && (nOffset + 1 < nCodeSize)) {
            const Instr::Type type = Instr::unpack(reinterpret_cast<const uchar *>(pCode + nOffset));
            const Instr::Type narrow = Instr::narrowInstructionType(type);
            const int nArgumentSize = (type == narrow) ? int(sizeof(qint8)) : int(sizeof(qint32));
            const int nArguments = nOffset + Instr::encodedLength(type);
            const int nCount = argumentCount(narrow);

            if ((narrow == Instr::Type::Debug) || (nCount < 0) || (nArguments + nCount * nArgumentSize > nCodeSize)) {
                break;
            }

            if (narrow == Instr::Type::TypeofName) {
                qint32 nName = qint8(pCode[nArguments]);

                if (type != narrow) {
                    memcpy(&nName, pCode + nArguments, sizeof(nName));
                }

                if ((nName >= 0) && (quint32(nName) < pUnit->unitData()->stringTableSize) &&
                    (sException == QString("ReferenceError: %1 is not defined").arg(pUnit->stringAt(nName)))) {
                    return true;
                }
            }

            nOffset = nArguments + nCount * nArgumentSize;
        }

        return false;
    }

    void exception()
    {
        if (bBusy || bStopped || !v4 || !bPauseOnException || !v4->currentStackFrame) {
            return;
        }

        QV4::Scope scope(v4);
        QV4::ScopedValue value(scope, *(v4->exceptionValue));
        ExceptionGuard guard(v4);

        const QString sException = value->toQStringNoThrow();

        if (isTypeofOfUnknown(sException)) {
            return;
        }

        baException = sException.toUtf8();
        pause(XSCRIPTDEBUG_REASON_EXCEPTION);
    }

    void script(const QString &sText, const QString &sFileName)
    {
        if (bBusy) {
            return;
        }

        const QString sUrl = XScriptUnit::urlOf(sFileName);
        int nIndex = hashScripts.value(sUrl, -1);

        if ((nIndex < 0) || (listScripts.at(nIndex).baText != sText.toUtf8())) {
            SCRIPT script = {};
            script.sName = sFileName;
            script.sUrl = sUrl;
            script.baName = sFileName.toUtf8();
            script.baText = sText.toUtf8();
            script.stStatement = findStatements(sText);

            if (nIndex < 0) {
                nIndex = listScripts.count();
                listScripts.append(script);
                hashScripts.insert(sUrl, nIndex);
            } else {
                listScripts[nIndex] = script;
            }
        }

        pLastFrame = nullptr;
        bNewScript = true;

        if (callbacks.pScript) {
            bBusy = true;
            callbacks.pScript(this, nIndex, callbacks.pUser);
            bBusy = false;
        }
    }

    QJSValue evaluate(int nFrame, const QString &sExpression, bool *pbError)
    {
        QV4::CppStackFrame *pFrame = frame(nFrame);
        *pbError = true;

        if (!pFrame) {
            return QJSValue();
        }

        ExceptionGuard guard(v4);
        QV4::Scope scope(v4);
        QV4::ScopedContext context(scope, pFrame->context());
        QV4::ScopedValue thisObject(scope, pFrame->thisObject());
        QV4::ScopedValue result(scope);
        QV4::Script script(context, QV4::Compiler::ContextType::Eval, sExpression, QStringLiteral("<expression>"));

        setModes(&script, pFrame->v4Function && pFrame->v4Function->isStrict(), 0);
        script.parse();

        if (!v4->hasException) {
            result = script.run(thisObject);
        }

        if (v4->hasException) {
            result = v4->catchException();
        } else {
            *pbError = false;
        }

        return toValue(v4, result->asReturnedValue());
    }

    void describe(const QString &sName, const QJSValue &value, XSCRIPTDEBUG_VALUE *pValue)
    {
        QString sType;
        QString sText;
        bool bChildren = false;

        if (value.isUndefined()) {
            sType = sText = QStringLiteral("undefined");
        } else if (value.isNull()) {
            sType = sText = QStringLiteral("null");
        } else if (value.isBool()) {
            sType = QStringLiteral("boolean");
            sText = value.toString();
        } else if (value.isNumber()) {
            const double dValue = value.toNumber();

            sType = QStringLiteral("number");
            sText = value.toString();

            if ((dValue >= 10) && (dValue <= 9007199254740992.0) && (dValue == (double)(quint64)dValue)) {
                sText += QString(QStringLiteral(" (0x%1)")).arg((quint64)dValue, 0, 16);
            }
        } else if (value.isString()) {
            sType = QStringLiteral("string");
            sText = quoted(value.toString());
        } else if (value.isError()) {
            sType = QStringLiteral("error");
            sText = value.toString();
            bChildren = true;
        } else if (value.isCallable()) {
            sType = QStringLiteral("function");
            sText = QString(QStringLiteral("function %1()")).arg(value.property(QStringLiteral("name")).toString());
            bChildren = true;
        } else if (value.isArray()) {
            sType = QStringLiteral("array");
            sText = QString(QStringLiteral("Array [%1]")).arg(value.property(QStringLiteral("length")).toUInt());
            bChildren = true;
        } else if (value.isRegExp()) {
            sType = QStringLiteral("object");
            sText = value.toString();
        } else {
            sType = QStringLiteral("object");
            sText = value.isQObject() ? QStringLiteral("[native object]") : QStringLiteral("[object]");
            bChildren = true;
        }

        pValue->pName = copyText(sName);
        pValue->pType = copyText(sType);
        pValue->pText = copyText(sText);
        pValue->nHandle = 0;

        if (bChildren) {
            listValues.append(value);
            pValue->nHandle = listValues.count();
        }
    }

    XSCRIPTDEBUG_VALUES *values(const QList<QPair<QString, QJSValue>> &listNamed, bool bTruncated)
    {
        XSCRIPTDEBUG_VALUES *pResult = new XSCRIPTDEBUG_VALUES;
        pResult->nCount = listNamed.count();
        pResult->bTruncated = bTruncated;
        pResult->pValues = new XSCRIPTDEBUG_VALUE[(size_t)listNamed.count() + 1];

        for (int i = 0; i < listNamed.count(); i++) {
            describe(listNamed.at(i).first, listNamed.at(i).second, &(pResult->pValues[i]));
        }

        return pResult;
    }

    void collectContext(QV4::Heap::ExecutionContext *pContext, QSet<QString> *pNames, QList<QPair<QString, QJSValue>> *pList)
    {
        QV4::Scope scope(v4);
        QV4::ScopedContext context(scope, pContext);
        QV4::Heap::InternalClass *pClass = context->internalClass();

        for (uint i = 0; (i < pClass->size) && (pList->count() < g_nMaxValues); i++) {
            const QString sName = keyAt(v4, pClass, i);

            if (sName.isEmpty() || pNames->contains(sName)) {
                continue;
            }

            pNames->insert(sName);

            QV4::ScopedString name(scope, v4->newString(sName));
            QV4::ScopedValue value(scope, context->getProperty(name));

            if (v4->hasException) {  // let/const before its line
                v4->catchException();
                value = QV4::Encode::undefined();
            }

            pList->append(qMakePair(sName, toValue(v4, value->asReturnedValue())));
        }
    }
};

namespace {
class Bridge : public QV4::Debugging::Debugger {
public:
    explicit Bridge(XSCRIPTDEBUG *pDebug) : m_pDebug(pDebug)
    {
    }

    bool pauseAtNextOpportunity() const override
    {
        return m_pDebug != nullptr;
    }
    void maybeBreakAtInstruction() override
    {
        if (m_pDebug) {
            m_pDebug->line();
        }
    }
    void enteringFunction() override
    {
        if (m_pDebug && !m_pDebug->bBusy) {
            m_pDebug->bEntered = true;
        }
    }
    void leavingFunction(const QV4::ReturnedValue &) override
    {
    }
    void aboutToThrow() override
    {
        if (m_pDebug) {
            m_pDebug->exception();
        }
    }

    XSCRIPTDEBUG *m_pDebug;
};
}  // namespace

int xscriptdebug_is_available(void)
{
    return 1;
}

XSCRIPTDEBUG *xscriptdebug_create(const XSCRIPTDEBUG_CALLBACKS *pCallbacks)
{
    if (!pCallbacks || (pCallbacks->nSize != sizeof(XSCRIPTDEBUG_CALLBACKS))) {
        return nullptr;
    }

    XSCRIPTDEBUG *pResult = new XSCRIPTDEBUG;
    pResult->callbacks = *pCallbacks;

    return pResult;
}

void xscriptdebug_free(XSCRIPTDEBUG *pDebug)
{
    if (pDebug) {
        xscriptdebug_detach(pDebug);
        delete pDebug;
    }
}

int xscriptdebug_attach(XSCRIPTDEBUG *pDebug, void *pEngine)
{
    if (!pDebug || !pEngine) {
        return 0;
    }

    xscriptdebug_detach(pDebug);

    QJSEngine *pJSEngine = static_cast<QJSEngine *>(pEngine);
    QV4::ExecutionEngine *v4 = pJSEngine->handle();

    if (v4->debugger()) {
        return 0;
    }

    QJSValueIterator it(pJSEngine->globalObject());

    while (it.next()) {
        pDebug->stGlobals.insert(it.name());
    }

    Bridge *pBridge = new Bridge(pDebug);

    v4->setDebugger(pBridge);  // The engine owns it now
    pDebug->pBridge = pBridge;
    {
        QMutexLocker locker(&(pDebug->mutex));
        pDebug->v4 = v4;
    }
    pDebug->timerIdle.start();

    return 1;
}

void xscriptdebug_detach(XSCRIPTDEBUG *pDebug)
{
    if (!pDebug || !pDebug->v4) {
        return;
    }

    if (pDebug->pBridge) {
        static_cast<Bridge *>(pDebug->pBridge.data())->m_pDebug = nullptr;
    }

    QMutexLocker locker(&(pDebug->mutex));

    pDebug->listValues.clear();
    pDebug->listUnits.clear();
    pDebug->hashUnits.clear();
    pDebug->stGlobals.clear();
    pDebug->pLastFrame = nullptr;
    pDebug->pBridge = nullptr;
    pDebug->v4 = nullptr;
}

void xscriptdebug_command(XSCRIPTDEBUG *pDebug, XSCRIPTDEBUG_COMMAND command)
{
    if (!pDebug) {
        return;
    }

    if (command == XSCRIPTDEBUG_COMMAND_STOP) {
        QMutexLocker locker(&(pDebug->mutex));

        pDebug->bStopped = true;

        if (pDebug->v4) {
            pDebug->interrupt();  // Ends loops without a line too
        }
    } else if (command != XSCRIPTDEBUG_COMMAND_PAUSE) {
        pDebug->nRunTo = 0;
        pDebug->bNewScript = false;
    }

    pDebug->command = command;
}

void xscriptdebug_run_to(XSCRIPTDEBUG *pDebug, const char *pScript, int nLine)
{
    if (pDebug && pScript) {
        pDebug->command = XSCRIPTDEBUG_COMMAND_CONTINUE;
        pDebug->sRunTo = QString::fromUtf8(pScript);
        pDebug->nRunTo = nLine;
    }
}

void xscriptdebug_set_pause_on_exception(XSCRIPTDEBUG *pDebug, int bPause)
{
    if (pDebug) {
        pDebug->bPauseOnException = (bPause != 0);
    }
}

int xscriptdebug_is_paused(const XSCRIPTDEBUG *pDebug)
{
    return pDebug && pDebug->bPaused;
}

int xscriptdebug_is_stopped(const XSCRIPTDEBUG *pDebug)
{
    return pDebug && pDebug->bStopped;
}

XSCRIPTDEBUG_REASON xscriptdebug_reason(const XSCRIPTDEBUG *pDebug)
{
    return pDebug ? pDebug->reason : XSCRIPTDEBUG_REASON_NONE;
}

const char *xscriptdebug_exception_text(const XSCRIPTDEBUG *pDebug)
{
    return pDebug ? pDebug->baException.constData() : "";
}

int xscriptdebug_script_count(const XSCRIPTDEBUG *pDebug)
{
    return pDebug ? (int)pDebug->listScripts.count() : 0;
}

const char *xscriptdebug_script_name(const XSCRIPTDEBUG *pDebug, int nScript)
{
    return ((nScript >= 0) && (nScript < xscriptdebug_script_count(pDebug))) ? pDebug->listScripts.at(nScript).baName.constData() : nullptr;
}

const char *xscriptdebug_script_text(const XSCRIPTDEBUG *pDebug, int nScript)
{
    return ((nScript >= 0) && (nScript < xscriptdebug_script_count(pDebug))) ? pDebug->listScripts.at(nScript).baText.constData() : nullptr;
}

int xscriptdebug_breakpoint_add(XSCRIPTDEBUG *pDebug, const char *pScript, int nLine)
{
    QMutexLocker locker(pDebug ? &(pDebug->mutex) : nullptr);

    if (!pDebug || !pScript || (nLine < 1)) {
        return 0;
    }

    int nResult = xscriptdebug_breakpoint_find(pDebug, pScript, nLine);

    if (!nResult) {
        BREAKPOINT breakpoint = {};
        breakpoint.nId = nResult = ++(pDebug->nLastId);
        breakpoint.sScript = QString::fromUtf8(pScript);
        breakpoint.baScript = pScript;
        breakpoint.nLine = nLine;
        breakpoint.bEnabled = true;
        pDebug->listBreakpoints.append(breakpoint);
        pDebug->updateLines();
    }

    return nResult;
}

int xscriptdebug_breakpoint_remove(XSCRIPTDEBUG *pDebug, int nId)
{
    QMutexLocker locker(pDebug ? &(pDebug->mutex) : nullptr);

    for (int i = 0; pDebug && (i < pDebug->listBreakpoints.count()); i++) {
        if (pDebug->listBreakpoints.at(i).nId == nId) {
            pDebug->listBreakpoints.removeAt(i);
            pDebug->updateLines();

            return 1;
        }
    }

    return 0;
}

void xscriptdebug_breakpoint_clear(XSCRIPTDEBUG *pDebug)
{
    QMutexLocker locker(pDebug ? &(pDebug->mutex) : nullptr);

    if (pDebug) {
        pDebug->listBreakpoints.clear();
        pDebug->updateLines();
    }
}

int xscriptdebug_breakpoint_count(const XSCRIPTDEBUG *pDebug)
{
    QMutexLocker locker(pDebug ? &(pDebug->mutex) : nullptr);

    return pDebug ? (int)pDebug->listBreakpoints.count() : 0;
}

int xscriptdebug_breakpoint_get(const XSCRIPTDEBUG *pDebug, int nIndex, XSCRIPTDEBUG_BREAKPOINT *pBreakpoint)
{
    QMutexLocker locker(pDebug ? &(pDebug->mutex) : nullptr);

    if (!pBreakpoint || (nIndex < 0) || (nIndex >= xscriptdebug_breakpoint_count(pDebug))) {
        return 0;
    }

    const BREAKPOINT &breakpoint = pDebug->listBreakpoints.at(nIndex);
    pBreakpoint->nId = breakpoint.nId;
    pBreakpoint->pScript = breakpoint.baScript.constData();
    pBreakpoint->pCondition = breakpoint.baCondition.constData();
    pBreakpoint->nLine = breakpoint.nLine;
    pBreakpoint->bEnabled = breakpoint.bEnabled;
    pBreakpoint->nIgnoreCount = breakpoint.nIgnoreCount;
    pBreakpoint->nHits = breakpoint.nHits;

    return 1;
}

int xscriptdebug_breakpoint_find(const XSCRIPTDEBUG *pDebug, const char *pScript, int nLine)
{
    QMutexLocker locker(pDebug ? &(pDebug->mutex) : nullptr);

    if (pDebug && pScript) {
        for (const BREAKPOINT &breakpoint : pDebug->listBreakpoints) {
            if ((breakpoint.nLine == nLine) && (breakpoint.baScript == pScript)) {
                return breakpoint.nId;
            }
        }
    }

    return 0;
}

int xscriptdebug_breakpoint_set_enabled(XSCRIPTDEBUG *pDebug, int nId, int bEnabled)
{
    QMutexLocker locker(pDebug ? &(pDebug->mutex) : nullptr);

    BREAKPOINT *pBreakpoint = pDebug ? pDebug->breakpoint(nId) : nullptr;

    if (!pBreakpoint) {
        return 0;
    }

    pBreakpoint->bEnabled = (bEnabled != 0);
    pDebug->updateLines();

    return 1;
}

int xscriptdebug_breakpoint_set_condition(XSCRIPTDEBUG *pDebug, int nId, const char *pCondition)
{
    QMutexLocker locker(pDebug ? &(pDebug->mutex) : nullptr);

    BREAKPOINT *pBreakpoint = pDebug ? pDebug->breakpoint(nId) : nullptr;

    if (!pBreakpoint) {
        return 0;
    }

    pBreakpoint->baCondition = QByteArray(pCondition).trimmed();

    return 1;
}

int xscriptdebug_breakpoint_set_ignore_count(XSCRIPTDEBUG *pDebug, int nId, int nCount)
{
    QMutexLocker locker(pDebug ? &(pDebug->mutex) : nullptr);

    BREAKPOINT *pBreakpoint = pDebug ? pDebug->breakpoint(nId) : nullptr;

    if (!pBreakpoint || (nCount < 0)) {
        return 0;
    }

    pBreakpoint->nIgnoreCount = nCount;

    return 1;
}

int xscriptdebug_breakpoint_hit(const XSCRIPTDEBUG *pDebug)
{
    return (pDebug && (pDebug->reason == XSCRIPTDEBUG_REASON_BREAKPOINT)) ? pDebug->nHit : 0;
}

int xscriptdebug_frame_count(XSCRIPTDEBUG *pDebug)
{
    return (pDebug && pDebug->bPaused) ? qMin(pDebug->depth(), g_nMaxFrames) : 0;
}

int xscriptdebug_frame_get(XSCRIPTDEBUG *pDebug, int nFrame, XSCRIPTDEBUG_FRAME *pFrame)
{
    QV4::CppStackFrame *pStackFrame = (pDebug && pFrame) ? pDebug->frame(nFrame) : nullptr;

    if (!pStackFrame) {
        return 0;
    }

    const int nScript = pDebug->scriptOf(pStackFrame);
    const bool bIsRoot = !parentOf(pStackFrame) || (pStackFrame->function() == QLatin1String("%entry"));

    pFrame->pScript = pDebug->keep((nScript >= 0) ? pDebug->listScripts.at(nScript).sName : pStackFrame->source());
    pFrame->pFunction = pDebug->keep(bIsRoot && (pStackFrame->function() == QLatin1String("%entry")) ? QString() : pStackFrame->function());
    pFrame->nLine = qAbs(pStackFrame->lineNumber());

    return 1;
}

XSCRIPTDEBUG_VALUES *xscriptdebug_variables(XSCRIPTDEBUG *pDebug, int nFrame, XSCRIPTDEBUG_SCOPE scope)
{
    QV4::CppStackFrame *pFrame = pDebug ? pDebug->frame(nFrame) : nullptr;

    if (!pFrame) {
        return nullptr;
    }

    ExceptionGuard guard(pDebug->v4);
    QList<QPair<QString, QJSValue>> listNamed;
    bool bTruncated = false;

    if (scope == XSCRIPTDEBUG_SCOPE_GLOBAL) {
        QV4::Scope v4Scope(pDebug->v4);
        QV4::ScopedValue global(v4Scope, *(pDebug->v4->globalObject));
        QJSValueIterator it(toValue(pDebug->v4, global->asReturnedValue()));

        while (it.next()) {
            if (!pDebug->stGlobals.contains(it.name())) {
                if (listNamed.count() == g_nMaxValues) {
                    bTruncated = true;
                    break;
                }

                listNamed.append(qMakePair(it.name(), it.value()));
            }
        }
    } else {
        QSet<QString> stNames;
        bool bLocal = true;

        if (scope == XSCRIPTDEBUG_SCOPE_LOCAL) {
            listNamed.append(qMakePair(QStringLiteral("this"), toValue(pDebug->v4, pFrame->thisObject())));
        }

        for (QV4::Heap::ExecutionContext *pContext = pFrame->context()->d(); pContext; pContext = pContext->outer) {
            const bool bIsCall = (pContext->type == QV4::Heap::ExecutionContext::Type_CallContext);

            if (!bIsCall && (pContext->type != QV4::Heap::ExecutionContext::Type_BlockContext)) {
                continue;
            }

            if (bLocal == (scope == XSCRIPTDEBUG_SCOPE_LOCAL)) {
                pDebug->collectContext(pContext, &stNames, &listNamed);
            }

            if (bIsCall) {
                bLocal = false;
            }
        }

        bTruncated = (listNamed.count() >= g_nMaxValues);
    }

    return pDebug->values(listNamed, bTruncated);
}

XSCRIPTDEBUG_VALUES *xscriptdebug_children(XSCRIPTDEBUG *pDebug, int nHandle)
{
    if (!pDebug || !pDebug->bPaused || (nHandle < 1) || (nHandle > pDebug->listValues.count())) {
        return nullptr;
    }

    ExceptionGuard guard(pDebug->v4);
    const QJSValue value = pDebug->listValues.at(nHandle - 1);
    QList<QPair<QString, QJSValue>> listNamed;
    bool bTruncated = false;
    QJSValueIterator it(value);

    while (it.next()) {
        if (listNamed.count() == g_nMaxValues) {
            bTruncated = true;
            break;
        }

        listNamed.append(qMakePair(it.name(), it.value()));
    }

    return pDebug->values(listNamed, bTruncated);
}

XSCRIPTDEBUG_VALUES *xscriptdebug_evaluate(XSCRIPTDEBUG *pDebug, int nFrame, const char *pExpression)
{
    if (!pDebug || !pExpression || !pDebug->frame(nFrame)) {
        return nullptr;
    }

    const QString sExpression = QString::fromUtf8(pExpression);
    bool bError = false;
    QList<QPair<QString, QJSValue>> listNamed;
    listNamed.append(qMakePair(sExpression, pDebug->evaluate(nFrame, sExpression, &bError)));

    ExceptionGuard guard(pDebug->v4);
    XSCRIPTDEBUG_VALUES *pResult = pDebug->values(listNamed, false);

    if (bError) {
        delete[] pResult->pValues[0].pType;
        pResult->pValues[0].pType = qstrdup("error");
    }

    return pResult;
}

void xscriptdebug_values_free(XSCRIPTDEBUG_VALUES *pValues)
{
    if (pValues) {
        for (int i = 0; i < pValues->nCount; i++) {
            delete[] pValues->pValues[i].pName;
            delete[] pValues->pValues[i].pType;
            delete[] pValues->pValues[i].pText;
        }

        delete[] pValues->pValues;
        delete pValues;
    }
}

void XScriptDebug_scriptEvaluated(QJSEngine *pEngine, const QString &sText, const QString &sFileName)
{
    Bridge *pBridge = dynamic_cast<Bridge *>(pEngine->handle()->debugger());

    if (pBridge && pBridge->m_pDebug) {
        pBridge->m_pDebug->script(sText, sFileName);
    }
}
#else
int xscriptdebug_is_available(void) { return 0; }
XSCRIPTDEBUG *xscriptdebug_create(const XSCRIPTDEBUG_CALLBACKS *) { return nullptr; }
void xscriptdebug_free(XSCRIPTDEBUG *) {}
int xscriptdebug_attach(XSCRIPTDEBUG *, void *) { return 0; }
void xscriptdebug_detach(XSCRIPTDEBUG *) {}
void xscriptdebug_command(XSCRIPTDEBUG *, XSCRIPTDEBUG_COMMAND) {}
void xscriptdebug_run_to(XSCRIPTDEBUG *, const char *, int) {}
void xscriptdebug_set_pause_on_exception(XSCRIPTDEBUG *, int) {}
int xscriptdebug_is_paused(const XSCRIPTDEBUG *) { return 0; }
int xscriptdebug_is_stopped(const XSCRIPTDEBUG *) { return 0; }
XSCRIPTDEBUG_REASON xscriptdebug_reason(const XSCRIPTDEBUG *) { return XSCRIPTDEBUG_REASON_NONE; }
const char *xscriptdebug_exception_text(const XSCRIPTDEBUG *) { return ""; }
int xscriptdebug_script_count(const XSCRIPTDEBUG *) { return 0; }
const char *xscriptdebug_script_name(const XSCRIPTDEBUG *, int) { return nullptr; }
const char *xscriptdebug_script_text(const XSCRIPTDEBUG *, int) { return nullptr; }
int xscriptdebug_breakpoint_add(XSCRIPTDEBUG *, const char *, int) { return 0; }
int xscriptdebug_breakpoint_remove(XSCRIPTDEBUG *, int) { return 0; }
void xscriptdebug_breakpoint_clear(XSCRIPTDEBUG *) {}
int xscriptdebug_breakpoint_count(const XSCRIPTDEBUG *) { return 0; }
int xscriptdebug_breakpoint_get(const XSCRIPTDEBUG *, int, XSCRIPTDEBUG_BREAKPOINT *) { return 0; }
int xscriptdebug_breakpoint_find(const XSCRIPTDEBUG *, const char *, int) { return 0; }
int xscriptdebug_breakpoint_set_enabled(XSCRIPTDEBUG *, int, int) { return 0; }
int xscriptdebug_breakpoint_set_condition(XSCRIPTDEBUG *, int, const char *) { return 0; }
int xscriptdebug_breakpoint_set_ignore_count(XSCRIPTDEBUG *, int, int) { return 0; }
int xscriptdebug_breakpoint_hit(const XSCRIPTDEBUG *) { return 0; }
int xscriptdebug_frame_count(XSCRIPTDEBUG *) { return 0; }
int xscriptdebug_frame_get(XSCRIPTDEBUG *, int, XSCRIPTDEBUG_FRAME *) { return 0; }
XSCRIPTDEBUG_VALUES *xscriptdebug_variables(XSCRIPTDEBUG *, int, XSCRIPTDEBUG_SCOPE) { return nullptr; }
XSCRIPTDEBUG_VALUES *xscriptdebug_children(XSCRIPTDEBUG *, int) { return nullptr; }
XSCRIPTDEBUG_VALUES *xscriptdebug_evaluate(XSCRIPTDEBUG *, int, const char *) { return nullptr; }
void xscriptdebug_values_free(XSCRIPTDEBUG_VALUES *) {}
void XScriptDebug_scriptEvaluated(QJSEngine *, const QString &, const QString &) {}
#endif

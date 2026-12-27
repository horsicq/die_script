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
#ifndef XSCRIPTCACHE_P_H
#define XSCRIPTCACHE_P_H

// Compiles a script apart from any engine and runs it in one. These are the steps of
// QJSEngine::evaluate(), split in two; they need Qt's private headers. die_script.cmake
// checks that this file compiles with the Qt in use before it is relied on.

#include <QDebug>
#include <QJSEngine>
#include <QScopedValueRollback>
#include <QUrl>
#include <type_traits>

#include <private/qjsvalue_p.h>
#include <private/qqmljsengine_p.h>
#include <private/qqmljslexer_p.h>
#include <private/qqmljsparser_p.h>
#include <private/qv4codegen_p.h>
#include <private/qv4compiler_p.h>
#include <private/qv4compilercontext_p.h>
#include <private/qv4engine_p.h>
#include <private/qv4function_p.h>
#include <private/qv4mm_p.h>
#include <private/qv4scopedvalue_p.h>
#include <private/qv4script_p.h>
#include <private/qv4stackframe_p.h>

#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
#include <QSharedPointer>
#include <cstdlib>
#include <cstring>
#include <private/qv4executablecompilationunit_p.h>
#endif

namespace XScriptUnit {
#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
typedef QQmlRefPointer<QV4::CompiledData::CompilationUnit> UNIT;

// The module took the names with Qt 6.11, the code generator before it.
template <typename Module>
Module makeModule(const QString &sUrl)
{
    if constexpr (std::is_constructible_v<Module, QString, QString, bool>) {
        return Module(sUrl, sUrl, false);
    } else {
        Q_UNUSED(sUrl)
        return Module(false);
    }
}

template <typename Codegen, typename Program, typename Module>
auto generate(Codegen *pCodegen, const QString &sUrl, const QString &sText, Program *pProgram, Module *pModule, int)
    -> decltype(pCodegen->generateFromProgram(sUrl, sUrl, sText, pProgram, pModule, QV4::Compiler::ContextType::Global))
{
    pCodegen->generateFromProgram(sUrl, sUrl, sText, pProgram, pModule, QV4::Compiler::ContextType::Global);
}

template <typename Codegen, typename Program, typename Module>
auto generate(Codegen *pCodegen, const QString &sUrl, const QString &sText, Program *pProgram, Module *pModule, long)
    -> decltype(pCodegen->generateFromProgram(sText, pProgram, pModule, QV4::Compiler::ContextType::Global))
{
    Q_UNUSED(sUrl)
    pCodegen->generateFromProgram(sText, pProgram, pModule, QV4::Compiler::ContextType::Global);
}
#else
// In Qt 5 an engine links itself to a unit, so only the generated data can be shared.
typedef QSharedPointer<QV4::CompiledData::CompilationUnit> UNIT;
#endif

inline QString urlOf(const QString &sFileName)
{
    if (!sFileName.startsWith(QLatin1Char(':'))) {
        return QUrl::fromLocalFile(sFileName).toString();
    }

    QUrl url;
    url.setPath(sFileName.mid(1));
    url.setScheme(QStringLiteral("qrc"));

    return url.toString();
}

// Null for a text with errors: evaluate() then reports them.
inline UNIT compile(const QString &sText, const QString &sFileName)
{
    if (sText.startsWith(QLatin1String("function("))) {
        return UNIT();
    }

    const QString sUrl = urlOf(sFileName);
#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
    QV4::Compiler::Module module = makeModule<QV4::Compiler::Module>(sUrl);
#else
    QV4::Compiler::Module module(false);
#endif
    QQmlJS::Engine engine;
    QQmlJS::Lexer lexer(&engine);
    lexer.setCode(sText, 1, false);
    QQmlJS::Parser parser(&engine);

    if (!parser.parseProgram() || !parser.diagnosticMessages().isEmpty()) {
        return UNIT();
    }

    QQmlJS::AST::Program *pProgram = QQmlJS::AST::cast<QQmlJS::AST::Program *>(parser.rootNode());

    if (!pProgram) {
        return UNIT();
    }

    QV4::Compiler::JSUnitGenerator generator(&module);
    QV4::Compiler::Codegen codegen(&generator, false);
    codegen.setUseFastLookups(false);
#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
    generate(&codegen, sUrl, sText, pProgram, &module, 0);

    return codegen.hasError() ? UNIT() : codegen.generateCompilationUnit();
#else
    codegen.generateFromProgram(sUrl, sUrl, sText, pProgram, &module, QV4::Compiler::ContextType::Global);

    return codegen.hasError() ? UNIT() : UNIT(new QV4::CompiledData::CompilationUnit(codegen.generateCompilationUnit()));
#endif
}

// Since Qt 6.8 the garbage is collected in steps of a few milliseconds. If such a step runs out
// of time before its first action, loading the next script crashes (GCCriticalSection marks the
// script with a mark stack that does not exist yet). Without a limit it is collected in one go.
template <typename MemoryManager>
auto collectGarbageAtOnce(MemoryManager *pManager, int) -> decltype(pManager->setGCTimeLimit(0))
{
    pManager->setGCTimeLimit(0);
}

template <typename MemoryManager>
void collectGarbageAtOnce(MemoryManager *, long)
{
}

inline void collectGarbageAtOnce(QJSEngine *pEngine)
{
    collectGarbageAtOnce(pEngine->handle()->memoryManager, 0);
}

// evaluate() inherits strict mode from the caller, and a debugger needs its own code.
inline bool canRun(QJSEngine *pEngine)
{
    QV4::ExecutionEngine *v4 = pEngine->handle();

    if (v4->debugger()) {
        return false;
    }
    if (v4->currentStackFrame) {
        return !v4->currentStackFrame->v4Function->isStrict();
    }

    return !(v4->globalCode && v4->globalCode->isStrict());
}

#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
inline QJSValue run(QJSEngine *pEngine, const UNIT &unit)
{
    QV4::ExecutionEngine *v4 = pEngine->handle();
    QV4::Scope scope(v4);
    QV4::ScopedValue result(scope);
    UNIT shared = unit;
    QV4::Script script(v4, nullptr, v4->insertCompilationUnit(std::move(shared)));

    result = script.run();

    if (scope.hasException()) {
        result = v4->catchException();
    }
    if (v4->isInterrupted.loadRelaxed()) {
        result = v4->newErrorObject(QStringLiteral("Interrupted"));
    }

    return QJSValuePrivate::fromReturnedValue(result->asReturnedValue());
}
#else
inline QJSValue run(QJSEngine *pEngine, const UNIT &unit)
{
    // Every engine gets its own copy and frees it. Marked as static, the data would not have to be
    // copied, but then strings of the results could point into it after the cache is gone.
    const size_t nSize = unit->unitData()->unitSize;
    void *pData = malloc(nSize);
    Q_CHECK_PTR(pData);
    memcpy(pData, unit->unitData(), nSize);

    QV4::ExecutionEngine *v4 = pEngine->handle();
    QV4::Scope scope(v4);
    QV4::ScopedValue result(scope);
    QV4::Script script(v4, nullptr,
                       QV4::ExecutableCompilationUnit::create(
                           QV4::CompiledData::CompilationUnit(static_cast<const QV4::CompiledData::Unit *>(pData), unit->fileName(), unit->finalUrlString())));

    result = script.run();

    if (v4->hasException) {
        result = v4->catchException();
    }
    if (v4->isInterrupted.loadAcquire()) {
        result = v4->newErrorObject(QStringLiteral("Interrupted"));
    }

    return QJSValue(v4, result->asReturnedValue());
}
#endif
}  // namespace XScriptUnit

#endif  // XSCRIPTCACHE_P_H

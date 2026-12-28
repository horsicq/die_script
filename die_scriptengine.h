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
#ifndef DIE_SCRIPTENGINE_H
#define DIE_SCRIPTENGINE_H

#include <QIODevice>
#include "xbinary.h"
#include "util_script.h"
#include "xscriptcache.h"
#include "xscriptengine.h"
#include "xscanengine.h"
#include "xscanengineprocess.h"

class DiE_ScriptEngine : public XScriptEngine {
    Q_OBJECT

public:
    struct BLRECORD {
        QString sType;
        QString sName;
    };

    DiE_ScriptEngine(QList<XScanEngine::SIGNATURE_RECORD> *pSignaturesList, QList<XScanEngine::SCANSTRUCT> *pListScanStructs, QIODevice *pDevice, XBinary::FT fileType,
                     XBinary::FILEPART filePart, XScanEngine::SCAN_OPTIONS *pScanOptions, XScriptCache *pScriptCache, XBinary::PDSTRUCT *pPdStruct);
    ~DiE_ScriptEngine();

    void _adjustScript(XBinary *pBinary, Binary_Script *pScript, const QString &sName);

    bool handleError(QString sPrefix, XSCRIPTVALUE value, QString *psErrorString);
    // QList<RESULT> getListLocalResult();
    // void clearListLocalResult();
    // static RESULT stringToResult(const QString &sString, bool bShowType, bool bShowVersion, bool bShowOptions);
    XSCRIPTVALUE evaluateEx(const XScanEngine::SCANID &parentId, const XScanEngine::SCANID &resultId, const QString &sProgram, const QString &sName,
                            const QString &sFileName);

    XSCRIPTVALUE evaluateSignature(const QString &sProgram, const QString &sFileName);

    bool isStopped();

private:
#ifdef QT_SCRIPT_LIB
    static QScriptValue includeScript(QScriptContext *pContext, QScriptEngine *pEngine);
    static QScriptValue _log(QScriptContext *pContext, QScriptEngine *pEngine);
    static QScriptValue _clearMessages(QScriptContext *pContext, QScriptEngine *pEngine);
    static QScriptValue _setResult(QScriptContext *pContext, QScriptEngine *pEngine);
    static QScriptValue _isResultPresent(QScriptContext *pContext, QScriptEngine *pEngine);
    static QScriptValue _getNumberOfResults(QScriptContext *pContext, QScriptEngine *pEngine);
    static QScriptValue _removeResult(QScriptContext *pContext, QScriptEngine *pEngine);
    static QScriptValue _isStop(QScriptContext *pContext, QScriptEngine *pEngine);
    static QScriptValue _encodingList(QScriptContext *pContext, QScriptEngine *pEngine);
    static QScriptValue _isConsoleMode(QScriptContext *pContext, QScriptEngine *pEngine);
    static QScriptValue _isLiteMode(QScriptContext *pContext, QScriptEngine *pEngine);
    static QScriptValue _isGuiMode(QScriptContext *pContext, QScriptEngine *pEngine);
    static QScriptValue _isLibraryMode(QScriptContext *pContext, QScriptEngine *pEngine);
    static QScriptValue _breakScan(QScriptContext *pContext, QScriptEngine *pEngine);
    static QScriptValue _getEngineVersion(QScriptContext *pContext, QScriptEngine *pEngine);
    static QScriptValue _getOS(QScriptContext *pContext, QScriptEngine *pEngine);
    static QScriptValue _scanBufferForEncryptedPe(QScriptContext *pContext, QScriptEngine *pEngine);
#endif

private slots:
    void includeScriptSlot(const QString &sScript);
    void _logSlot(const QString &sText);
    void _clearMessagesSlot();
    void _setResultSlot(const QString &sType, const QString &sName, const QString &sVersion, const QString &sInfo);
    void _isResultPresentSlot(bool *pbResult, const QString &sType, const QString &sName);
    void _getNumberOfResultsSlot(qint32 *pnResult, const QString &sType);
    void _removeResultSlot(const QString &sType, const QString &sName);
    void _isStopSlot(bool *pResult);
    void _encodingListSlot();
    void _isConsoleModeSlot(bool *pResult);
    void _isLiteModeSlot(bool *pResult);
    void _isGuiModeSlot(bool *pResult);
    void _isLibraryModeSlot(bool *pResult);
    void _breakScanSlot();
    void _getEngineVersionSlot(QString *pResult);
    void _getOSSlot(QString *pResult);
    void _getQtVersionSlot(QString *pResult);
    void _scanBufferForEncryptedPeSlot(QString *pResult, const QVariant &varData, qint64 nSize);

private:
    QList<XScanEngine::SIGNATURE_RECORD> *m_pSignaturesList;
    QList<XScanEngine::SCANSTRUCT> *m_pListScanStructs;
    QList<XBinary *> m_listBinaries;
    QList<QObject *> m_listScriptClasses;
    XScanEngine::SCAN_OPTIONS *m_pScanOptions;
    XScriptCache *m_pScriptCache;
    XBinary::PDSTRUCT *m_pPdStruct;

    XScanEngine::SCANID m_parentId;
    XScanEngine::SCANID m_resultId;  // TODO rename
    QString m_sName;                 // TODO rename
    QString m_sFileName;             // TODO rename

    QList<BLRECORD> m_listBLRecords;
    QStringList m_listMessages;      // Messages for the next result, see _clearMessages
    bool m_bIsStop;

#ifndef QT_SCRIPT_LIB
    die_global_script m_globalScript;
#endif
};

#endif  // DIE_SCRIPTENGINE_H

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
#include "die_scriptengine.h"

DiE_ScriptEngine::DiE_ScriptEngine(QList<XScanEngine::SIGNATURE_RECORD> *pSignaturesList, QList<XScanEngine::SCANSTRUCT> *pListScanStructs, QIODevice *pDevice,
                                   XBinary::FT fileType, XBinary::FILEPART filePart, XScanEngine::SCAN_OPTIONS *pScanOptions, XScriptCache *pScriptCache,
                                   XBinary::PDSTRUCT *pPdStruct)
    : XScriptEngine()
{
    m_parentId = {};
    m_resultId = {};

    m_pSignaturesList = pSignaturesList;
    m_pListScanStructs = pListScanStructs;
    m_pScanOptions = pScanOptions;
    m_pScriptCache = pScriptCache;
    m_pPdStruct = pPdStruct;

    m_bIsStop = false;

    // qRegisterMetaType<QList<quint32>>("QList<quint32>");

#ifdef QT_SCRIPT_LIB
    _addFunction(includeScript, "includeScript");
    _addFunction(_log, "_log");
    _addFunction(_clearMessages, "_clearMessages");
    _addFunction(_setResult, "_setResult");
    _addFunction(_isResultPresent, "_isResultPresent");
    _addFunction(_getNumberOfResults, "_getNumberOfResults");
    _addFunction(_removeResult, "_removeResult");
    _addFunction(_isStop, "_isStop");
    _addFunction(_encodingList, "_encodingList");
    _addFunction(_isConsoleMode, "_isConsoleMode");
    _addFunction(_isLiteMode, "_isLiteMode");
    _addFunction(_isGuiMode, "_isGuiMode");
    _addFunction(_isLibraryMode, "_isLibraryMode");
    _addFunction(_breakScan, "_breakScan");
    _addFunction(_getEngineVersion, "_getEngineVersion");
    _addFunction(_getOS, "_getOS");
    _addFunction(_scanBufferForEncryptedPe, "scanBufferForEncryptedPe");
#else
    connect(&m_globalScript, SIGNAL(includeScriptSignal(QString)), this, SLOT(includeScriptSlot(QString)), Qt::DirectConnection);
    connect(&m_globalScript, SIGNAL(_logSignal(QString)), this, SLOT(_logSlot(QString)), Qt::DirectConnection);
    connect(&m_globalScript, SIGNAL(_clearMessagesSignal()), this, SLOT(_clearMessagesSlot()), Qt::DirectConnection);
    connect(&m_globalScript, SIGNAL(_setResultSignal(QString, QString, QString, QString)), this, SLOT(_setResultSlot(QString, QString, QString, QString)),
            Qt::DirectConnection);
    connect(&m_globalScript, SIGNAL(_isResultPresentSignal(bool *, QString, QString)), this, SLOT(_isResultPresentSlot(bool *, QString, QString)), Qt::DirectConnection);
    connect(&m_globalScript, SIGNAL(_getNumberOfResultsSignal(qint32 *, QString)), this, SLOT(_getNumberOfResultsSlot(qint32 *, QString)), Qt::DirectConnection);
    connect(&m_globalScript, SIGNAL(_removeResultSignal(QString, QString)), this, SLOT(_removeResultSlot(QString, QString)), Qt::DirectConnection);
    connect(&m_globalScript, SIGNAL(_isStopSignal(bool *)), this, SLOT(_isStopSlot(bool *)), Qt::DirectConnection);
    connect(&m_globalScript, SIGNAL(_encodingListSignal()), this, SLOT(_encodingListSlot()), Qt::DirectConnection);
    connect(&m_globalScript, SIGNAL(_isConsoleModeSignal(bool *)), this, SLOT(_isConsoleModeSlot(bool *)), Qt::DirectConnection);
    connect(&m_globalScript, SIGNAL(_isLiteModeSignal(bool *)), this, SLOT(_isLiteModeSlot(bool *)), Qt::DirectConnection);
    connect(&m_globalScript, SIGNAL(_isGuiModeSignal(bool *)), this, SLOT(_isGuiModeSlot(bool *)), Qt::DirectConnection);
    connect(&m_globalScript, SIGNAL(_isLibraryModeSignal(bool *)), this, SLOT(_isLibraryModeSlot(bool *)), Qt::DirectConnection);
    connect(&m_globalScript, SIGNAL(_breakScanSignal()), this, SLOT(_breakScanSlot()), Qt::DirectConnection);
    connect(&m_globalScript, SIGNAL(_getEngineVersionSignal(QString *)), this, SLOT(_getEngineVersionSlot(QString *)), Qt::DirectConnection);
    connect(&m_globalScript, SIGNAL(_getOSSignal(QString *)), this, SLOT(_getOSSlot(QString *)), Qt::DirectConnection);
    connect(&m_globalScript, SIGNAL(_getQtVersionSignal(QString *)), this, SLOT(_getQtVersionSlot(QString *)), Qt::DirectConnection);
    connect(&m_globalScript, SIGNAL(scanBufferForEncryptedPeSignal(QString *, QVariant, qint64)), this, SLOT(_scanBufferForEncryptedPeSlot(QString *, QVariant, qint64)),
            Qt::DirectConnection);

    QJSValue valueGlobalScript = newQObject(&m_globalScript);
    globalObject().setProperty("includeScript", valueGlobalScript.property("includeScript"));
    globalObject().setProperty("_log", valueGlobalScript.property("_log"));
    globalObject().setProperty("_clearMessages", valueGlobalScript.property("_clearMessages"));
    globalObject().setProperty("_setResult", valueGlobalScript.property("_setResult"));
    globalObject().setProperty("_isResultPresent", valueGlobalScript.property("_isResultPresent"));
    globalObject().setProperty("_getNumberOfResults", valueGlobalScript.property("_getNumberOfResults"));
    globalObject().setProperty("_removeResult", valueGlobalScript.property("_removeResult"));
    globalObject().setProperty("_isStop", valueGlobalScript.property("_isStop"));
    globalObject().setProperty("_encodingList", valueGlobalScript.property("_encodingList"));
    globalObject().setProperty("_isConsoleMode", valueGlobalScript.property("_isConsoleMode"));
    globalObject().setProperty("_isLiteMode", valueGlobalScript.property("_isLiteMode"));
    globalObject().setProperty("_isGuiMode", valueGlobalScript.property("_isGuiMode"));
    globalObject().setProperty("_isLibraryMode", valueGlobalScript.property("_isLibraryMode"));
    globalObject().setProperty("_breakScan", valueGlobalScript.property("_breakScan"));
    globalObject().setProperty("_getEngineVersion", valueGlobalScript.property("_getEngineVersion"));
    globalObject().setProperty("_getOS", valueGlobalScript.property("_getOS"));
    globalObject().setProperty("_getQtVersion", valueGlobalScript.property("_getQtVersion"));
    globalObject().setProperty("scanBufferForEncryptedPe", valueGlobalScript.property("scanBufferForEncryptedPe"));
#endif

    Binary_Script::OPTIONS scriptOptions = XScanEngine::createScriptOptions(pScanOptions);

    Util_script *pUtilScript = new Util_script;
    _addClass(pUtilScript, "Util");
    m_listScriptClasses.append(pUtilScript);

    if (XBinary::checkFileType(XBinary::FT_BINARY, fileType)) {
        XBinary *pBinary = new XBinary(pDevice);
        Binary_Script *pExtraScript = new Binary_Script(pBinary, filePart, scriptOptions, pPdStruct);
        _adjustScript(pBinary, pExtraScript, "Binary");
    } else if (XBinary::checkFileType(XBinary::FT_COM, fileType)) {
        XCOM *pCOM = new XCOM(pDevice);
        COM_Script *pExtraScript = new COM_Script(pCOM, filePart, scriptOptions, pPdStruct);
        _adjustScript(pCOM, pExtraScript, "COM");
    } else if (XBinary::checkFileType(XBinary::FT_PE, fileType)) {
        XPE *pPE = new XPE(pDevice);
        PE_Script *pExtraScript = new PE_Script(pPE, filePart, scriptOptions, pPdStruct);
        _adjustScript(pPE, pExtraScript, "PE");
    } else if (XBinary::checkFileType(XBinary::FT_ELF, fileType)) {
        XELF *pELF = new XELF(pDevice);
        ELF_Script *pExtraScript = new ELF_Script(pELF, filePart, scriptOptions, pPdStruct);
        _adjustScript(pELF, pExtraScript, "ELF");
    } else if (XBinary::checkFileType(XBinary::FT_MACHO, fileType)) {
        XMACH *pMACH = new XMACH(pDevice);
        MACH_Script *pExtraScript = new MACH_Script(pMACH, filePart, scriptOptions, pPdStruct);
        _adjustScript(pMACH, pExtraScript, "MACH");
    } else if (XBinary::checkFileType(XBinary::FT_NE, fileType)) {
        XNE *pNE = new XNE(pDevice);
        NE_Script *pExtraScript = new NE_Script(pNE, filePart, scriptOptions, pPdStruct);
        _adjustScript(pNE, pExtraScript, "NE");
    } else if (XBinary::checkFileType(XBinary::FT_LE, fileType)) {
        XLE *pLE = new XLE(pDevice);
        LE_Script *pExtraScript = new LE_Script(pLE, filePart, scriptOptions, pPdStruct);
        _adjustScript(pLE, pExtraScript, "LE");
    } else if (XBinary::checkFileType(XBinary::FT_LX, fileType)) {
        XLE *pLE = new XLE(pDevice);
        LX_Script *pExtraScript = new LX_Script(pLE, filePart, scriptOptions, pPdStruct);
        _adjustScript(pLE, pExtraScript, "LX");
    } else if (XBinary::checkFileType(XBinary::FT_MSDOS, fileType)) {
        XMSDOS *pXMSDOS = new XMSDOS(pDevice);
        MSDOS_Script *pExtraScript = new MSDOS_Script(pXMSDOS, filePart, scriptOptions, pPdStruct);
        _adjustScript(pXMSDOS, pExtraScript, "MSDOS");
    } else if (XBinary::checkFileType(XBinary::FT_ARCHIVE, fileType)) {
        Archive_Script *pExtraScript = nullptr;

        QSet<XBinary::FT> fileTypes = XBinary::getFileTypes(pDevice, XBinary::FT_FLAG_ARCHIVES);
        XBinary::FT _fileType = XBinary::_getPrefFileType(&fileTypes);

        XArchive *_pArchive = static_cast<XArchive *>(XFormats::createClass(_fileType, pDevice));

        if (_pArchive) {
            pExtraScript = new Archive_Script(_pArchive, filePart, scriptOptions, pPdStruct);
            _adjustScript(_pArchive, pExtraScript, "Archive");
        }
    } else if (XBinary::checkFileType(XBinary::FT_IMAGE, fileType)) {
        Image_Script *pExtraScript = nullptr;

        QSet<XBinary::FT> fileTypes = XBinary::getFileTypes(pDevice, XBinary::FT_FLAG_IMAGES);

        XBinary *_pImage = nullptr;

        if (fileTypes.contains(XBinary::FT_JPEG)) {
            _pImage = new XJpeg(pDevice);
            pExtraScript = new Jpeg_Script((XJpeg *)_pImage, filePart, scriptOptions, pPdStruct);
        } else if (fileTypes.contains(XBinary::FT_PNG)) {
            _pImage = new XPNG(pDevice);
            pExtraScript = new PNG_Script((XPNG *)_pImage, filePart, scriptOptions, pPdStruct);
        }
        // TODO more
        _adjustScript(_pImage, pExtraScript, "Image");
    } else if (XBinary::checkFileType(XBinary::FT_RAR, fileType)) {
        XRar *pRAR = new XRar(pDevice);
        Archive_Script *pExtraScript = new Archive_Script(pRAR, filePart, scriptOptions, pPdStruct);
        _adjustScript(pRAR, pExtraScript, "RAR");
    } else if (XBinary::checkFileType(XBinary::FT_ISO9660, fileType)) {
        XISO9660 *pISO = new XISO9660(pDevice);
        ISO9660_Script *pExtraScript = new ISO9660_Script(pISO, filePart, scriptOptions, pPdStruct);
        _adjustScript(pISO, pExtraScript, "ISO9660");
    } else if (XBinary::checkFileType(XBinary::FT_ZIP, fileType)) {
        XZip *pZIP = new XZip(pDevice);
        ZIP_Script *pExtraScript = new ZIP_Script(pZIP, filePart, scriptOptions, pPdStruct);
        _adjustScript(pZIP, pExtraScript, "ZIP");
    } else if (XBinary::checkFileType(XBinary::FT_JAR, fileType)) {
        XJAR *pJAR = new XJAR(pDevice);
        JAR_Script *pExtraScript = new JAR_Script(pJAR, filePart, scriptOptions, pPdStruct);
        _adjustScript(pJAR, pExtraScript, "JAR");
    } else if (XBinary::checkFileType(XBinary::FT_APK, fileType)) {
        XAPK *pAPK = new XAPK(pDevice);
        APK_Script *pExtraScript = new APK_Script(pAPK, filePart, scriptOptions, pPdStruct);
        _adjustScript(pAPK, pExtraScript, "APK");
    } else if (XBinary::checkFileType(XBinary::FT_IPA, fileType)) {
        XIPA *pIPA = new XIPA(pDevice);
        IPA_Script *pExtraScript = new IPA_Script(pIPA, filePart, scriptOptions, pPdStruct);
        _adjustScript(pIPA, pExtraScript, "IPA");
    } else if (XBinary::checkFileType(XBinary::FT_NPM, fileType)) {
        XNPM *pNPNM = new XNPM(pDevice);
        NPM_Script *pExtraScript = new NPM_Script(pNPNM, filePart, scriptOptions, pPdStruct);
        _adjustScript(pNPNM, pExtraScript, "NPM");
    } else if (XBinary::checkFileType(XBinary::FT_MACHOFAT, fileType)) {
        XMACHOFat *pMachofat = new XMACHOFat(pDevice);
        MACHOFAT_Script *pExtraScript = new MACHOFAT_Script(pMachofat, filePart, scriptOptions, pPdStruct);
        _adjustScript(pMachofat, pExtraScript, "MACHOFAT");
    } else if (XBinary::checkFileType(XBinary::FT_DOS16M, fileType)) {
        XDOS16 *pDOS16 = new XDOS16(pDevice);
        DOS16M_Script *pExtraScript = new DOS16M_Script(pDOS16, filePart, scriptOptions, pPdStruct);
        _adjustScript(pDOS16, pExtraScript, "DOS16M");
    } else if (XBinary::checkFileType(XBinary::FT_DOS4G, fileType)) {
        XDOS16 *pDOS16 = new XDOS16(pDevice);
        DOS4G_Script *pExtraScript = new DOS4G_Script(pDOS16, filePart, scriptOptions, pPdStruct);
        _adjustScript(pDOS16, pExtraScript, "DOS4G");
    } else if (XBinary::checkFileType(XBinary::FT_DEX, fileType)) {
        XDEX *pDEX = new XDEX(pDevice);
        DEX_Script *pExtraScript = new DEX_Script(pDEX, filePart, scriptOptions, pPdStruct);
        _adjustScript(pDEX, pExtraScript, "DEX");
    } else if (XBinary::checkFileType(XBinary::FT_AMIGAHUNK, fileType)) {
        XAmigaHunk *pAmiga = new XAmigaHunk(pDevice);
        Amiga_Script *pExtraScript = new Amiga_Script(pAmiga, filePart, scriptOptions, pPdStruct);
        _adjustScript(pAmiga, pExtraScript, "Amiga");
    } else if (XBinary::checkFileType(XBinary::FT_ATARIST, fileType)) {
        XAtariST *pAtariST = new XAtariST(pDevice);
        AtariST_Script *pExtraScript = new AtariST_Script(pAtariST, filePart, scriptOptions, pPdStruct);
        _adjustScript(pAtariST, pExtraScript, "GEMDOS");
        _addClass(pExtraScript, "AtariST");  // legacy name of GEMDOS
    } else if (XBinary::checkFileType(XBinary::FT_FAT, fileType)) {
        // Floppy disk images: the Binary methods under the database folder's name (db/FAT, db/MSA).
        XBinary *pFAT = new XBinary(pDevice);
        Binary_Script *pExtraScript = new Binary_Script(pFAT, filePart, scriptOptions, pPdStruct);
        _adjustScript(pFAT, pExtraScript, "FAT");
    } else if (XBinary::checkFileType(XBinary::FT_MSA, fileType)) {
        XBinary *pMSA = new XBinary(pDevice);
        Binary_Script *pExtraScript = new Binary_Script(pMSA, filePart, scriptOptions, pPdStruct);
        _adjustScript(pMSA, pExtraScript, "MSA");
    } else if (XBinary::checkFileType(XBinary::FT_JAVACLASS, fileType)) {
        XJavaClass *pAmiga = new XJavaClass(pDevice);
        JavaClass_Script *pExtraScript = new JavaClass_Script(pAmiga, filePart, scriptOptions, pPdStruct);
        _adjustScript(pAmiga, pExtraScript, "JavaClass");
    } else if (XBinary::checkFileType(XBinary::FT_PYC, fileType)) {
        XPYC *pPYC = new XPYC(pDevice);
        PYC_Script *pExtraScript = new PYC_Script(pPYC, filePart, scriptOptions, pPdStruct);
        _adjustScript(pPYC, pExtraScript, "PYC");
    } else if (XBinary::checkFileType(XBinary::FT_PDF, fileType)) {
        XPDF *pPDF = new XPDF(pDevice);
        PDF_Script *pExtraScript = new PDF_Script(pPDF, filePart, scriptOptions, pPdStruct);
        _adjustScript(pPDF, pExtraScript, "PDF");
    } else if (XBinary::checkFileType(XBinary::FT_CFBF, fileType)) {
        XCFBF *pCFBF = new XCFBF(pDevice);
        CFBF_Script *pExtraScript = new CFBF_Script(pCFBF, filePart, scriptOptions, pPdStruct);
        _adjustScript(pCFBF, pExtraScript, "CFBF");
    } else if (XBinary::checkFileType(XBinary::FT_JPEG, fileType)) {
        XJpeg *pJpeg = new XJpeg(pDevice);
        Jpeg_Script *pExtraScript = new Jpeg_Script(pJpeg, filePart, scriptOptions, pPdStruct);
        _adjustScript(pJpeg, pExtraScript, "Jpeg");
    } else if (XBinary::checkFileType(XBinary::FT_PNG, fileType)) {
        XPNG *pPNG = new XPNG(pDevice);
        PNG_Script *pExtraScript = new PNG_Script(pPNG, filePart, scriptOptions, pPdStruct);
        _adjustScript(pPNG, pExtraScript, "PNG");
    } else if (XBinary::checkFileType(XBinary::FT_CLI_ASSEMBLY, fileType)) {
        XCLIAssembly *pCliAssembly = new XCLIAssembly(pDevice);
        DOTNET_Script *pExtraScript = new DOTNET_Script(pCliAssembly, filePart, scriptOptions, pPdStruct);
        _adjustScript(pCliAssembly, pExtraScript, "DOTNET");
    }

    // TODO APKS
}

DiE_ScriptEngine::~DiE_ScriptEngine()
{
    {
        qint32 nNumberOfRecords = m_listBinaries.count();

        for (qint32 i = 0; i < nNumberOfRecords; i++) {
            delete m_listBinaries.at(i);
        }
    }

    {
        qint32 nNumberOfRecords = m_listScriptClasses.count();

        for (qint32 i = 0; i < nNumberOfRecords; i++) {
            delete m_listScriptClasses.at(i);
        }
    }
}

void DiE_ScriptEngine::_adjustScript(XBinary *pBinary, Binary_Script *pScript, const QString &sName)
{
    if (pScript) {
        connect(pScript, SIGNAL(errorMessage(QString)), this, SIGNAL(errorMessage(QString)));
        connect(pScript, SIGNAL(warningMessage(QString)), this, SIGNAL(warningMessage(QString)));
        connect(pScript, SIGNAL(infoMessage(QString)), this, SIGNAL(infoMessage(QString)));
    }

    _addClass(pScript, "Binary");

    if (sName != "Binary") {
        _addClass(pScript, sName);
    }

    m_listBinaries.append(pBinary);
    m_listScriptClasses.append(pScript);
}

bool DiE_ScriptEngine::handleError(QString sPrefix, XSCRIPTVALUE value, QString *psErrorString)
{
    bool bResult = true;

    if (value.isError()) {
        // TODO Check more information
        *psErrorString = QString("%1: %2: %4").arg(sPrefix).arg(value.property("lineNumber").toString()).arg(value.toString());

#ifdef QT_DEBUG
        qDebug("%s", (*psErrorString).toUtf8().data());
#endif

        bResult = false;
    }

    return bResult;
}

XSCRIPTVALUE DiE_ScriptEngine::evaluateEx(const XScanEngine::SCANID &parentId, const XScanEngine::SCANID &resultId, const QString &sProgram, const QString &sName,
                                          const QString &sFileName)
{
    m_parentId = parentId;
    m_resultId = resultId;
    m_sName = sName;
    m_sFileName = sFileName;
    m_listMessages.clear();

    return evaluateSignature(sProgram, sFileName);
}

XSCRIPTVALUE DiE_ScriptEngine::evaluateSignature(const QString &sProgram, const QString &sFileName)
{
    return m_pScriptCache ? m_pScriptCache->evaluate(this, sProgram, sFileName) : evaluate(sProgram, sFileName);
}

bool DiE_ScriptEngine::isStopped()
{
    return m_bIsStop;
}

// QList<DiE_ScriptEngine::RESULT> DiE_ScriptEngine::getListLocalResult()
// {
//     return g_listResult;
// }

// void DiE_ScriptEngine::clearListLocalResult()
// {
//     g_listResult.clear();
// }

#ifdef QT_SCRIPT_LIB
QScriptValue DiE_ScriptEngine::includeScript(QScriptContext *pContext, QScriptEngine *pEngine)
{
    QScriptValue result;

    DiE_ScriptEngine *pScriptEngine = static_cast<DiE_ScriptEngine *>(pEngine);

    if (pScriptEngine) {
        pEngine->currentContext()->setActivationObject(pEngine->currentContext()->parentContext()->activationObject());

        QString sScript = pContext->argument(0).toString();

        pScriptEngine->includeScriptSlot(sScript);
    }

    return result;
}
#endif
#ifdef QT_SCRIPT_LIB
QScriptValue DiE_ScriptEngine::_log(QScriptContext *pContext, QScriptEngine *pEngine)
{
    QScriptValue result;

    DiE_ScriptEngine *pScriptEngine = static_cast<DiE_ScriptEngine *>(pEngine);

    if (pScriptEngine) {
        QString sText = pContext->argument(0).toString();

        pScriptEngine->_logSlot(sText);
    }

    return result;
}
#endif
#ifdef QT_SCRIPT_LIB
QScriptValue DiE_ScriptEngine::_clearMessages(QScriptContext *pContext, QScriptEngine *pEngine)
{
    Q_UNUSED(pContext)

    QScriptValue result;

    DiE_ScriptEngine *pScriptEngine = static_cast<DiE_ScriptEngine *>(pEngine);

    if (pScriptEngine) {
        pScriptEngine->_clearMessagesSlot();
    }

    return result;
}
#endif
#ifdef QT_SCRIPT_LIB
QScriptValue DiE_ScriptEngine::_setResult(QScriptContext *pContext, QScriptEngine *pEngine)
{
    QScriptValue result;

    DiE_ScriptEngine *pScriptEngine = static_cast<DiE_ScriptEngine *>(pEngine);

    if (pScriptEngine) {
        QString sType = pContext->argument(0).toString();
        QString sName = pContext->argument(1).toString();
        QString sVersion = pContext->argument(2).toString();
        QString sOptions = pContext->argument(3).toString();

        pScriptEngine->_setResultSlot(sType, sName, sVersion, sOptions);
    }

    return result;
}
#endif
#ifdef QT_SCRIPT_LIB
QScriptValue DiE_ScriptEngine::_isResultPresent(QScriptContext *pContext, QScriptEngine *pEngine)
{
    QScriptValue result;

    DiE_ScriptEngine *pScriptEngine = static_cast<DiE_ScriptEngine *>(pEngine);

    if (pScriptEngine) {
        QString sType = pContext->argument(0).toString();
        QString sName = pContext->argument(1).toString();
        bool bResult = false;

        pScriptEngine->_isResultPresentSlot(&bResult, sType, sName);

        result = bResult;
    }

    return result;
}
#endif
#ifdef QT_SCRIPT_LIB
QScriptValue DiE_ScriptEngine::_getNumberOfResults(QScriptContext *pContext, QScriptEngine *pEngine)
{
    QScriptValue result;

    DiE_ScriptEngine *pScriptEngine = static_cast<DiE_ScriptEngine *>(pEngine);

    if (pScriptEngine) {
        QString sType = pContext->argument(0).toString();
        qint32 nResult = 0;

        pScriptEngine->_getNumberOfResultsSlot(&nResult, sType);

        result = nResult;
    }

    return result;
}
#endif
#ifdef QT_SCRIPT_LIB
QScriptValue DiE_ScriptEngine::_removeResult(QScriptContext *pContext, QScriptEngine *pEngine)
{
    QScriptValue result;

    DiE_ScriptEngine *pScriptEngine = static_cast<DiE_ScriptEngine *>(pEngine);

    if (pScriptEngine) {
        QString sType = pContext->argument(0).toString();
        QString sName = pContext->argument(1).toString();

        pScriptEngine->_removeResultSlot(sType, sName);
    }

    return result;
}
#endif
#ifdef QT_SCRIPT_LIB
QScriptValue DiE_ScriptEngine::_isStop(QScriptContext *pContext, QScriptEngine *pEngine)
{
    Q_UNUSED(pContext)

    QScriptValue result;

    DiE_ScriptEngine *pScriptEngine = static_cast<DiE_ScriptEngine *>(pEngine);

    if (pScriptEngine) {
        bool bResult = false;

        pScriptEngine->_isStopSlot(&bResult);

        result = bResult;
    }

    return result;
}
#endif
#ifdef QT_SCRIPT_LIB
QScriptValue DiE_ScriptEngine::_encodingList(QScriptContext *pContext, QScriptEngine *pEngine)
{
    Q_UNUSED(pContext)

    QScriptValue result;

    DiE_ScriptEngine *pScriptEngine = static_cast<DiE_ScriptEngine *>(pEngine);

    if (pScriptEngine) {
        bool bResult = false;

        pScriptEngine->_encodingListSlot();

        result = bResult;
    }

    return result;
}
#endif
#ifdef QT_SCRIPT_LIB
QScriptValue DiE_ScriptEngine::_isConsoleMode(QScriptContext *pContext, QScriptEngine *pEngine)
{
    Q_UNUSED(pContext)

    QScriptValue result;

    DiE_ScriptEngine *pScriptEngine = static_cast<DiE_ScriptEngine *>(pEngine);

    if (pScriptEngine) {
        bool bResult = false;

        pScriptEngine->_isConsoleModeSlot(&bResult);

        result = bResult;
    }

    return result;
}
#endif
#ifdef QT_SCRIPT_LIB
QScriptValue DiE_ScriptEngine::_isGuiMode(QScriptContext *pContext, QScriptEngine *pEngine)
{
    Q_UNUSED(pContext)

    QScriptValue result;

    DiE_ScriptEngine *pScriptEngine = static_cast<DiE_ScriptEngine *>(pEngine);

    if (pScriptEngine) {
        bool bResult = false;

        pScriptEngine->_isGuiModeSlot(&bResult);

        result = bResult;
    }

    return result;
}
#endif
#ifdef QT_SCRIPT_LIB
QScriptValue DiE_ScriptEngine::_isLiteMode(QScriptContext *pContext, QScriptEngine *pEngine)
{
    Q_UNUSED(pContext)

    QScriptValue result;

    DiE_ScriptEngine *pScriptEngine = static_cast<DiE_ScriptEngine *>(pEngine);

    if (pScriptEngine) {
        bool bResult = false;

        pScriptEngine->_isLiteModeSlot(&bResult);

        result = bResult;
    }

    return result;
}
#endif
#ifdef QT_SCRIPT_LIB
QScriptValue DiE_ScriptEngine::_isLibraryMode(QScriptContext *pContext, QScriptEngine *pEngine)
{
    Q_UNUSED(pContext)

    QScriptValue result;

    DiE_ScriptEngine *pScriptEngine = static_cast<DiE_ScriptEngine *>(pEngine);

    if (pScriptEngine) {
        bool bResult = false;

        pScriptEngine->_isLibraryModeSlot(&bResult);

        result = bResult;
    }

    return result;
}
#endif
#ifdef QT_SCRIPT_LIB
QScriptValue DiE_ScriptEngine::_breakScan(QScriptContext *pContext, QScriptEngine *pEngine)
{
    Q_UNUSED(pContext)

    QScriptValue result;

    DiE_ScriptEngine *pScriptEngine = static_cast<DiE_ScriptEngine *>(pEngine);

    if (pScriptEngine) {
        pScriptEngine->_breakScanSlot();
    }

    return result;
}
#endif
#ifdef QT_SCRIPT_LIB
QScriptValue DiE_ScriptEngine::_getEngineVersion(QScriptContext *pContext, QScriptEngine *pEngine)
{
    Q_UNUSED(pContext)

    QScriptValue result;

    DiE_ScriptEngine *pScriptEngine = static_cast<DiE_ScriptEngine *>(pEngine);

    if (pScriptEngine) {
        QString sResult;

        pScriptEngine->_getEngineVersionSlot(&sResult);

        result = sResult;
    }

    return result;
}
#endif
#ifdef QT_SCRIPT_LIB
QScriptValue DiE_ScriptEngine::_getOS(QScriptContext *pContext, QScriptEngine *pEngine)
{
    Q_UNUSED(pContext)

    QScriptValue result;

    DiE_ScriptEngine *pScriptEngine = static_cast<DiE_ScriptEngine *>(pEngine);

    if (pScriptEngine) {
        QString sResult;

        pScriptEngine->_getOSSlot(&sResult);

        result = sResult;
    }

    return result;
}

QScriptValue DiE_ScriptEngine::_scanBufferForEncryptedPe(QScriptContext *pContext, QScriptEngine *pEngine)
{
    QScriptValue result;
    DiE_ScriptEngine *pScriptEngine = static_cast<DiE_ScriptEngine *>(pEngine);

    if (pScriptEngine) {
        QString sResult;
        QVariant varData;
        qint64 nSize = -1;

        if (pContext->argumentCount() > 0) {
            varData = pContext->argument(0).toVariant();
        }
        if (pContext->argumentCount() > 1) {
            nSize = pContext->argument(1).toInteger();
        }

        pScriptEngine->_scanBufferForEncryptedPeSlot(&sResult, varData, nSize);
        result = sResult;
    }

    return result;
}
#endif

void DiE_ScriptEngine::includeScriptSlot(const QString &sScript)
{
    bool bSuccess = false;

    qint32 nNumberOfSignatures = m_pSignaturesList->count();

    for (qint32 i = 0; i < nNumberOfSignatures; i++) {
        const XScanEngine::SIGNATURE_RECORD &signatureRecord = m_pSignaturesList->at(i);

        if ((signatureRecord.fileType == XBinary::FT_UNKNOWN) && (m_pScanOptions->bUseCustomDatabase || (signatureRecord.databaseType == XScanEngine::DT_MAIN))) {
            if (signatureRecord.sName.toUpper() == sScript.toUpper()) {
                XSCRIPTVALUE value = evaluateSignature(signatureRecord.sText, sScript);

                if (value.isError()) {
                    emit errorMessage(QString("includeScript %1: %2: %3").arg(sScript).arg(value.property("lineNumber").toString()).arg(value.toString()));
                }

                bSuccess = true;

                break;
            }
        }
    }

    if (!bSuccess) {
        emit errorMessage(QString("%1: %2").arg(tr("Cannot find")).arg(sScript));
    }
}

void DiE_ScriptEngine::_logSlot(const QString &sText)
{
#ifdef QT_DEBUG
    qDebug("LOG: %s", sText.toUtf8().data());
#endif
    XBinary::setPdStructInfoString(m_pPdStruct, sText);

    m_listMessages.append(sText);

    emit infoMessage(sText);
}

void DiE_ScriptEngine::_clearMessagesSlot()
{
    m_listMessages.clear();
}

void DiE_ScriptEngine::_setResultSlot(const QString &sType, const QString &sName, const QString &sVersion, const QString &sInfo)
{
    bool bAdd = true;

    qint32 nNumberOfResults = m_listBLRecords.count();

    for (qint32 i = 0; i < nNumberOfResults; i++) {
        if ((m_listBLRecords.at(i).sType.toUpper() == sType.toUpper()) &&
            ((m_listBLRecords.at(i).sName.toUpper() == sName.toUpper()) || (m_listBLRecords.at(i).sName == ""))) {
            bAdd = false;
            break;
        }
    }

    if (bAdd) {
        XScanEngine::SCANSTRUCT ssRecord = {};

        // TODO IDs
        ssRecord.id = m_resultId;
        ssRecord.parentId = m_parentId;

        ssRecord.varInfo = m_sName;
        ssRecord.varInfo2 = m_sFileName;
        ssRecord.listMessages = m_listMessages;

        ssRecord.sType = sType;
        ssRecord.bIsHeuristic = XScanEngine::isHeurType(sType);
        ssRecord.bIsAHeuristic = XScanEngine::isAHeurType(sType);
        ssRecord.nPrio = XScanEngine::typeToPrio(sType);
        // ssRecord.bIsProtection = XScanEngine::isProtection(sType);
        // ssRecord.bIsBundle = XScanEngine::isBundle(sType);
        ssRecord.type = XScanEngine::recordTypeStringToId(sType);
        ssRecord.name = XScanEngine::recordNameStringToId(sName);

        // A NUL that a rule read from the file would cut the output there
        ssRecord.sName = QString(sName).remove(QChar(0));
        ssRecord.sVersion = QString(sVersion).remove(QChar(0));
        ssRecord.sInfo = QString(sInfo).remove(QChar(0));
        // ssRecord.sFullString = QString("%1: %2(%3)[%4]").arg(ssRecord.sType).arg(ssRecord.sName).arg(ssRecord.sVersion).arg(ssRecord.sOptions);
        // ssRecord.sResult = QString("%1(%2)[%3]").arg(ssRecord.sName).arg(ssRecord.sVersion).arg(ssRecord.sOptions);

        bool bAdd = false;
        bool bStop = false;

        if (m_pScanOptions->bIsFirstWrapperScan) {
            if (XScanEngine::isProtection(sType) || XScanEngine::isBundle(sType)) {
                bAdd = true;
                bStop = true;
            }
        } else {
            bAdd = true;
        }

        if (bAdd) {
            m_pListScanStructs->append(ssRecord);
        }

        if (bStop) {
            m_bIsStop = true;
        }
    }
}

void DiE_ScriptEngine::_isResultPresentSlot(bool *pbResult, const QString &sType, const QString &sName)
{
    *pbResult = false;

    qint32 nNumberOfResults = m_pListScanStructs->count();

    for (qint32 i = 0; i < nNumberOfResults; i++) {
        if ((m_pListScanStructs->at(i).sType.toUpper() == sType.toUpper()) && ((m_pListScanStructs->at(i).sName.toUpper() == sName.toUpper()) || (sName == ""))) {
            *pbResult = true;
            break;
        }
    }
}

void DiE_ScriptEngine::_getNumberOfResultsSlot(qint32 *pnResult, const QString &sType)
{
    *pnResult = 0;

    qint32 nNumberOfResults = m_pListScanStructs->count();

    for (qint32 i = 0; i < nNumberOfResults; i++) {
        if ((m_pListScanStructs->at(i).sType.toUpper() == sType.toUpper()) || (sType == "")) {
            (*pnResult)++;
        }
    }
}

void DiE_ScriptEngine::_removeResultSlot(const QString &sType, const QString &sName)
{
    BLRECORD blRecord;
    blRecord.sType = sType;
    blRecord.sName = sName;

    m_listBLRecords.append(blRecord);

    // Remove every result of the type whose name matches; an empty name is a
    // wildcard for the whole type, as in the blacklist check for later results.
    for (qint32 i = m_pListScanStructs->count() - 1; i >= 0; i--) {
        if ((m_pListScanStructs->at(i).sType.toUpper() == sType.toUpper()) &&
            ((sName == "") || (m_pListScanStructs->at(i).sName.toUpper() == sName.toUpper()))) {
            m_pListScanStructs->removeAt(i);
        }
    }
}

void DiE_ScriptEngine::_isStopSlot(bool *pResult)
{
    *pResult = XBinary::isPdStructStopped(m_pPdStruct);
}

void DiE_ScriptEngine::_encodingListSlot()
{
#if (QT_VERSION_MAJOR < 6) || defined(QT_CORE5COMPAT_LIB)
    QList<QString> listCodePages = XOptions::getCodePages(false);

    qint32 nNumberOfCodePages = listCodePages.count();

    for (qint32 i = 0; i < nNumberOfCodePages; i++) {
        emit infoMessage(listCodePages.at(i));
    }
#endif
}

void DiE_ScriptEngine::_isConsoleModeSlot(bool *pResult)
{
    bool bConsole = false;
#ifndef QT_GUI_LIB
    bConsole = true;
#endif
    *pResult = bConsole && (qApp->applicationName() == "die");
}

void DiE_ScriptEngine::_isLiteModeSlot(bool *pResult)
{
    *pResult = (qApp->applicationName() == "diel");
}

void DiE_ScriptEngine::_isGuiModeSlot(bool *pResult)
{
    bool bGui = false;
#ifdef QT_GUI_LIB
    bGui = true;
#endif
    *pResult = bGui && (qApp->applicationName() == "die");
}

void DiE_ScriptEngine::_isLibraryModeSlot(bool *pResult)
{
    *pResult = (qApp->applicationName() == "");
}

void DiE_ScriptEngine::_breakScanSlot()
{
    XBinary::setPdStructStopped(m_pPdStruct);
}

void DiE_ScriptEngine::_getEngineVersionSlot(QString *pResult)
{
    QDate qDate = QDate::fromString(__DATE__, "MMM dd yyyy");

    *pResult = QString("%1.%2").arg(qApp->applicationVersion()).arg(qDate.toString("yyyy.MM.dd"));
}

void DiE_ScriptEngine::_getOSSlot(QString *pResult)
{
    *pResult = XOptions::getBundleIdToString(XOptions::getBundle());
}

void DiE_ScriptEngine::_getQtVersionSlot(QString *pResult)
{
    *pResult = QString::fromLatin1(QT_VERSION_STR);
}

void DiE_ScriptEngine::_scanBufferForEncryptedPeSlot(QString *pResult, const QVariant &varData, qint64 nSize)
{
    if (!pResult) {
        return;
    }

    if (varData.type() == QVariant::ByteArray) {
        QByteArray ba = varData.toByteArray();
        qint64 sz = (nSize >= 0 && nSize <= ba.size()) ? nSize : ba.size();
        *pResult = XBinary::scanBufferForEncryptedPe(ba.constData(), sz);
    } else if (varData.canConvert<QVariantList>()) {
        QVariantList list = varData.toList();
        qint32 count = (nSize >= 0 && nSize <= list.size()) ? (qint32)nSize : list.size();
        QByteArray ba;
        ba.resize(count);
        char *pData = ba.data();
        for (qint32 i = 0; i < count; i++) {
            pData[i] = (char)(list.at(i).toUInt() & 0xFF);
        }
        *pResult = XBinary::scanBufferForEncryptedPe(ba.constData(), count);
    } else if (varData.canConvert<qint64>() && (nSize > 0) && !m_listBinaries.isEmpty()) {
        qint64 nOffset = varData.toLongLong();
        *pResult = m_listBinaries.first()->scanBufferForEncryptedPe(nOffset, nSize, m_pPdStruct);
    } else {
        *pResult = QString();
    }
}

// DiE_ScriptEngine::RESULT DiE_ScriptEngine::stringToResult(const QString &sString, bool bShowType, bool bShowVersion, bool bShowOptions)
// {
//     QString sStringTmp = sString;
//     RESULT result = {};

//     if (bShowType) {
//         result.sType = sStringTmp.section(": ", 0, 0);
//         sStringTmp = sStringTmp.section(": ", 1, -1);
//     }

//     QString _sString = sStringTmp;

//     if (bShowOptions) {
//         if (_sString.count("[") == 1) {
//             result.sName = _sString.section("[", 0, 0);
//             result.sOptions = _sString.section("[", 1, -1).section("]", 0, 0);
//             _sString = _sString.section("[", 0, 0);
//         }
//     }

//     if (bShowVersion) {
//         if (_sString.count("(") == 1) {
//             result.sVersion = _sString.section("(", 1, -1).section(")", 0, 0);
//             result.sName = _sString.section("(", 0, 0);
//         }
//     }

//     return result;
// }

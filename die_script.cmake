include_directories(${CMAKE_CURRENT_LIST_DIR})

if (NOT DEFINED XDISASMCORE_SOURCES)
    include(${CMAKE_CURRENT_LIST_DIR}/../XDisasmCore/xdisasmcore.cmake)
    set(DIE_SCRIPT_SOURCES ${DIE_SCRIPT_SOURCES} ${XDISASMCORE_SOURCES})
endif()
if (NOT DEFINED XSCANENGINE_SOURCES)
    include(${CMAKE_CURRENT_LIST_DIR}/../XScanEngine/xscanengine.cmake)
    set(DIE_SCRIPT_SOURCES ${DIE_SCRIPT_SOURCES} ${XSCANENGINE_SOURCES})
endif()
if (NOT DEFINED DETECTITEASY_SOURCES)
    include(${CMAKE_CURRENT_LIST_DIR}/../Detect-It-Easy/detectiteasy.cmake)
endif()
# if (NOT DEFINED XGITHUB_SOURCES)
#     include(${CMAKE_CURRENT_LIST_DIR}/../XGithub/xgithub.cmake)
#     set(DIE_SCRIPT_SOURCES ${DIE_SCRIPT_SOURCES} ${XGITHUB_SOURCES})
# endif()

set(DIE_SCRIPT_SOURCES
    ${DIE_SCRIPT_SOURCES}
    ${CMAKE_CURRENT_LIST_DIR}/die_script.cpp
    ${CMAKE_CURRENT_LIST_DIR}/die_script.h
    ${CMAKE_CURRENT_LIST_DIR}/die_scriptengine.cpp
    ${CMAKE_CURRENT_LIST_DIR}/die_scriptengine.h
    # ${CMAKE_CURRENT_LIST_DIR}/die_scriptdatabaseupdate.cpp
    # ${CMAKE_CURRENT_LIST_DIR}/die_scriptdatabaseupdate.h
    ${CMAKE_CURRENT_LIST_DIR}/die_global_script.cpp
    ${CMAKE_CURRENT_LIST_DIR}/die_global_script.h
    ${CMAKE_CURRENT_LIST_DIR}/xscriptcache.cpp
    ${CMAKE_CURRENT_LIST_DIR}/xscriptcache.h
    ${CMAKE_CURRENT_LIST_DIR}/xscriptcache_p.h
    ${CMAKE_CURRENT_LIST_DIR}/xscriptdebug.cpp
    ${CMAKE_CURRENT_LIST_DIR}/xscriptdebug.h
    ${CMAKE_CURRENT_LIST_DIR}/xscriptengine.cpp
    ${CMAKE_CURRENT_LIST_DIR}/xscriptengine.h
    ${CMAKE_CURRENT_LIST_DIR}/util_script.cpp
    ${CMAKE_CURRENT_LIST_DIR}/util_script.h
)

# With QJSEngine (Qt 6, or Qt 5.15 with Qt Qml) the signatures can be compiled once and used by every scan. That takes Qt's private
# headers and ties the program to the exact Qt version it was built with, so it is off by default
# where Qt is a system package that is updated on its own. xscriptcache.cpp works without it too.
if (WIN32 OR APPLE)
    set(DIE_SCRIPT_CACHE_DEFAULT ON)
else()
    set(DIE_SCRIPT_CACHE_DEFAULT OFF)
endif()
option(DIE_SCRIPT_CACHE "Compile the signatures once per database (QJSEngine, private API)" ${DIE_SCRIPT_CACHE_DEFAULT})

set(DIE_SCRIPT_QT "")
if (TARGET Qt6::Qml)
    set(DIE_SCRIPT_QT Qt6)
elseif (TARGET Qt5::Qml AND NOT Qt5Qml_VERSION VERSION_LESS 5.15 AND (DIE_QT5_QML OR NOT DEFINED DIE_QT5_QML))
    set(DIE_SCRIPT_QT Qt5)
endif()

if (DIE_SCRIPT_CACHE AND DIE_SCRIPT_QT)
    if ((DIE_SCRIPT_QT STREQUAL "Qt6") AND NOT TARGET Qt6::QmlPrivate)
        find_package(Qt6 QUIET OPTIONAL_COMPONENTS QmlPrivate)
    endif()

    if (TARGET ${DIE_SCRIPT_QT}::QmlPrivate)
        include(CheckCXXSourceCompiles)
        set(DIE_SCRIPT_SAVED_LIBRARIES ${CMAKE_REQUIRED_LIBRARIES})
        set(DIE_SCRIPT_SAVED_INCLUDES ${CMAKE_REQUIRED_INCLUDES})
        list(APPEND CMAKE_REQUIRED_LIBRARIES ${DIE_SCRIPT_QT}::QmlPrivate ${DIE_SCRIPT_QT}::CorePrivate ${DIE_SCRIPT_QT}::Qml ${DIE_SCRIPT_QT}::Core)
        list(APPEND CMAKE_REQUIRED_INCLUDES ${CMAKE_CURRENT_LIST_DIR})
        check_cxx_source_compiles("
            #include \"xscriptcache_p.h\"
            int main()
            {
                QJSEngine engine;
                XScriptUnit::UNIT unit = XScriptUnit::compile(QString(), QString());
                return XScriptUnit::canRun(&engine) && XScriptUnit::run(&engine, unit).isError();
            }" DIE_SCRIPT_CACHE_COMPILES)
        set(CMAKE_REQUIRED_LIBRARIES ${DIE_SCRIPT_SAVED_LIBRARIES})
        set(CMAKE_REQUIRED_INCLUDES ${DIE_SCRIPT_SAVED_INCLUDES})
    endif()

    if (DIE_SCRIPT_CACHE_COMPILES)
        set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/xscriptcache.cpp ${CMAKE_CURRENT_LIST_DIR}/xscriptdebug.cpp PROPERTIES
            COMPILE_DEFINITIONS XSCRIPTCACHE_COMPILED
            INCLUDE_DIRECTORIES "$<TARGET_PROPERTY:${DIE_SCRIPT_QT}::QmlPrivate,INTERFACE_INCLUDE_DIRECTORIES>;$<TARGET_PROPERTY:${DIE_SCRIPT_QT}::CorePrivate,INTERFACE_INCLUDE_DIRECTORIES>")
    else()
        message(STATUS "die_script: this Qt cannot compile the signatures in advance")
    endif()
endif()

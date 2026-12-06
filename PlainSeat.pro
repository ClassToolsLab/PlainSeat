include(../../deps/WECore/WEPaths.pri)

QT += core gui widgets
QT += statemachine
CONFIG += c++20

TEMPLATE = lib
CONFIG += plugin
TARGET = PlainSeat

LIBS += -luser32 -lshell32

win32 {
    CONFIG(debug, debug|release) {
        DESTDIR  = ../../src/debug/$$WE_PACKAGES_DIR/PlainSeat
    } else {
        DESTDIR  = ../../src/release/$$WE_PACKAGES_DIR/PlainSeat
    }
}
win32:CONFIG(release, debug|release): LIBS += -L../../src/release -lrostercore -lwecore
else:win32:CONFIG(debug, debug|release): LIBS += -L../../src/debug/ -lrostercore -lwecore
unix {
    target.path = $$[QT_INSTALL_PLUGINS]/generic
}
!isEmpty(target.path): INSTALLS += target
INCLUDEPATH += ../../deps/WECore/include
INCLUDEPATH += ../../deps/RosterCore/include
include(../../deps/WECore/WECore.pri)

SOURCES +=  \
    plainseatplugin.cpp \
    plainseatstore.cpp \
    plainseatengine.cpp \
    plainseatpage.cpp \
    layoutrosterpresenter.cpp \
    layoutrosterview.cpp \
    executionlistwidget.cpp \
    recordpropertypanel.cpp \
    functionpage.cpp \
    mainpage.cpp \
    layoutpage.cpp \
    classroomlayouteditor.cpp \
    seatcanvas.cpp \
    rosterpage.cpp \
    grouppage.cpp

HEADERS +=  \
    plainseatplugin.h \
    plainseatmodel.h \
    plainseatstore.h \
    plainseatengine.h \
    plainseatpage.h \
    layoutrosterpresenter.h \
    layoutrosterview.h \
    executionlistwidget.h \
    recordpropertypanel.h \
    functionpage.h \
    mainpage.h \
    layoutpage.h \
    classroomlayouteditor.h \
    seatcanvas.h \
    rosterpage.h \
    grouppage.h

RESOURCES += \
    resources.qrc

DISTFILES += \
    metadata.json

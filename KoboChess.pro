QT += widgets
CONFIG += c++14 release
TEMPLATE = app
TARGET = kobochess
SOURCES += src/main.cpp
HEADERS += src/chess.hpp src/engine.hpp
QMAKE_CXXFLAGS += -pthread
QMAKE_LFLAGS += -pthread

!isEmpty(TOUCH_REPLAY) {
    TARGET = touch-replay
    CONFIG += c++17
    QT += core-private gui-private
    DEFINES += FBINK_FOR_KOBO TOUCH_REPLAY
    INCLUDEPATH += $$TOUCH_REPLAY/src $$TOUCH_REPLAY/FBInk
    SOURCES += $$TOUCH_REPLAY/src/kobotouchhandler.cpp $$TOUCH_REPLAY/src/kobokeyhandler.cpp
    HEADERS += $$TOUCH_REPLAY/src/kobotouchhandler.h $$TOUCH_REPLAY/src/kobokeyhandler.h
}

// Exercise the pinned QPA's real Qt 5 decoder via its test constructor.
#pragma once
#include "kobotouchhandler.h"
#include <fcntl.h>
#include <unistd.h>
#include <memory>

class SnowReplay {
    int channel[2];
    std::unique_ptr<KoboTouchHandler> reader;
    void event(unsigned short type, unsigned short code, int value) {
        input_event e{};
        e.type = type;
        e.code = code;
        e.value = value;
        if (write(channel[1], &e, sizeof(e)) != sizeof(e))
            qFatal("touch pipe");
    }

  public:
    SnowReplay() {
        if (pipe2(channel, O_NONBLOCK | O_CLOEXEC))
            qFatal("pipe2");
        KoboTouchSettings settings;
        settings.debug = qEnvironmentVariableIsSet("KOBOTOUCH_DEBUG");
        const QRect screen(0, 0, 1072, 1448);
        QWindowSystemInterface::handleScreenGeometryChange(qApp->primaryScreen(), screen, screen);
        QWindowSystemInterface::flushWindowSystemEvents();
        settings.protocol = KoboTouchProtocol::Snow;
        settings.uprightWidth = 1072;
        settings.uprightHeight = 1448;
        settings.swapXY = settings.mirrorX = true;
        KoboTouchCapabilities caps;
        caps.hasMtPosition = true;
        caps.mtMaxX = 1447;
        caps.mtMaxY = 1071;
        caps.mtPressureMax = 255;
        reader.reset(new KoboTouchHandler(channel[0], caps, settings));
        reader->startReading();
    }
    ~SnowReplay() {
        reader->stopReading();
        close(channel[1]);
    }
    void tap(QPoint screen) {
        qInfo() << "Snow tap" << screen << QGuiApplication::topLevelAt(screen);
        for (int down : {1, 0}) {
            event(EV_KEY, BTN_TOUCH, down);
            event(EV_ABS, ABS_MT_TRACKING_ID, 0);
            event(EV_ABS, ABS_MT_POSITION_X, screen.y());
            event(EV_ABS, ABS_MT_POSITION_Y, 1071 - screen.x());
            event(EV_ABS, 0x3a, down * 40); // ABS_MT_PRESSURE, also on old kernel headers
            event(EV_SYN, SYN_MT_REPORT, 0);
            event(EV_SYN, SYN_REPORT, 0);
            QApplication::processEvents();
            QWindowSystemInterface::flushWindowSystemEvents();
            QApplication::processEvents();
        }
    }
};

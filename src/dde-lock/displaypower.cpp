// SPDX-License-Identifier: GPL-3.0-or-later

#include "lockworker.h"

#include <QGuiApplication>
#ifndef ENABLE_DSS_SNIPE
#include <QX11Info>
#endif
#include <X11/Xlib.h>
#include <X11/extensions/dpms.h>

// Do not use Xwayland's virtual display to infer the compositor's power state.
std::optional<bool> LockWorker::displayPowerOn()
{
#ifdef ENABLE_DSS_SNIPE
    auto *x11 = qGuiApp->nativeInterface<QNativeInterface::QX11Application>();
    Display *display = x11 ? x11->display() : nullptr;
#else
    Display *display = QX11Info::isPlatformX11() ? QX11Info::display() : nullptr;
#endif
    if (!display)
        return std::nullopt;

    int eventBase, errorBase;
    if (!DPMSQueryExtension(display, &eventBase, &errorBase))
        return std::nullopt;

    CARD16 level;
    BOOL enabled;
    if (!DPMSInfo(display, &level, &enabled))
        return std::nullopt;

    return !enabled || level == DPMSModeOn;
}

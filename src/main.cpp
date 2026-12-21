// SPDX-License-Identifier: GPL-3.0-or-later
#include <QApplication>
#include <QFile>

#include "ui/MainWindow.h"
#include "ui/ThemeManager.h"

extern "C" {
#include "minipro.h"
}

namespace {
// Headless mode, launched by MainWindow through QProcess. minipro's firmware
// updater reopens the USB device internally and leaks that handle, which would
// block this process's own re-detection — a short-lived child avoids it.
int runFirmwareUpdate(const QString &path)
{
    minipro_handle_t *handle = minipro_open(NO_VERBOSE);
    if (!handle) {
        fprintf(stderr, "Firmware update: no programmer detected.\n");
        return 1;
    }
    auto *cmdopts = static_cast<cmdopts_t *>(calloc(1, sizeof(cmdopts_t)));
    handle->cmdopts = cmdopts;

    fprintf(stderr, "Programmer firmware: %s\n", handle->firmware_str);

    // minipro asks "continue? y/n" on stdin; the GUI already asked us.
    ungetc('y', stdin);

    const QByteArray pathUtf8 = QFile::encodeName(path);
    const int rc = minipro_firmware_update(handle, pathUtf8.constData());

    handle->cmdopts = nullptr;  // don't let minipro_close free our struct
    free(cmdopts);
    minipro_close(handle);

    fprintf(stderr, "Firmware update: %s\n", rc == 0 ? "OK" : "FAILED");
    return rc == 0 ? 0 : 1;
}
}  // namespace

int main(int argc, char *argv[])
{
    if (argc == 3 && QString::fromLocal8Bit(argv[1]) == QLatin1String("--firmware-update"))
        return runFirmwareUpdate(QString::fromLocal8Bit(argv[2]));

    QApplication app(argc, argv);
    QApplication::setApplicationName("xgecu-gui");
    QApplication::setOrganizationName("xgecu-gui");
    QApplication::setApplicationVersion("0.6.0");

    // Style/palette/fonts before any widget exists, so the first paint is
    // already themed (no flash of the OS default).
    ThemeManager::instance().loadFromSettings();

    MainWindow w;
    w.show();
    return app.exec();
}

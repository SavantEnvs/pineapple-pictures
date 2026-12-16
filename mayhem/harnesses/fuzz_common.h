// Shared helpers for the pineapple-pictures harnesses: the app opens images by PATH,
// so each input is written to a scratch file under $TMPDIR and handed over as a path.
#pragma once
#include <QByteArray>
#include <QString>
#include <QtGlobal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unistd.h>

namespace ppfuzz {

// Silence qDebug()/qWarning(): Exiv2Wrapper::cacheSection logs every tag. Installed once, never
// changed by an input.
inline void quietHandler(QtMsgType type, const QMessageLogContext &, const QString &msg)
{
    if (type == QtFatalMsg) {
        fprintf(stderr, "qFatal: %s\n", qPrintable(msg));
        abort();
    }
}

// Offscreen platform, private config dir: set before the Q*Application exists.
inline void setupEnv()
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    const char *tmp = getenv("TMPDIR");
    std::string tmpl = std::string(tmp && *tmp ? tmp : "/tmp") + "/ppfuzz-cfg-XXXXXX";
    if (char *dir = mkdtemp(&tmpl[0])) {
        qputenv("XDG_CONFIG_HOME", dir);
    }
    qInstallMessageHandler(quietHandler);
}

// Writes the input to a fresh scratch file (with `suffix`) and returns its path, or "" on failure.
inline std::string writeInput(const uint8_t *data, size_t size, const char *suffix)
{
    const char *tmp = getenv("TMPDIR");
    std::string path = std::string(tmp && *tmp ? tmp : "/tmp") + "/ppfuzz-in-XXXXXX" + suffix;
    int fd = mkstemps(&path[0], (int)strlen(suffix));
    if (fd < 0) return std::string();
    size_t off = 0;
    while (off < size) {
        ssize_t n = write(fd, data + off, size - off);
        if (n <= 0) { close(fd); unlink(path.c_str()); return std::string(); }
        off += (size_t)n;
    }
    close(fd);
    return path;
}

} // namespace ppfuzz

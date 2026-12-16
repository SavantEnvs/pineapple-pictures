// Fuzzes the main viewer's open path: GraphicsView::showFileFromPath(path) (app/graphicsview.cpp)
// -> QImageReader decode / QMovie (animated) / QSvgRenderer (.svg) and GraphicsScene's items
// (app/graphicsscene.cpp). The first input byte picks the file suffix, since the app chooses the
// SVG renderer purely by a ".svg" suffix; the rest is the file content.
#include "graphicsview.h"
#include "graphicsscene.h"
#include "fuzz_common.h"

#include <QApplication>
#include <QCoreApplication>

static QApplication *g_app;
static GraphicsView *g_view;

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
    ppfuzz::setupEnv();
    static int argc = 1;
    static char arg0[] = "fuzz_view";
    static char *argv[] = {arg0, nullptr};
    g_app = new QApplication(argc, argv);
    // The view is long-lived as in the app; every showFileFromPath() clears the scene first
    // (GraphicsScene::showImage/showText/showSvg/showAnimated all call clear()).
    g_view = new GraphicsView();
    g_view->setScene(new GraphicsScene(g_view));
    g_view->resize(320, 240);
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    if (size < 1) return -1;
    const char *suffix = (data[0] & 1) ? ".svg" : ".img";
    const std::string path = ppfuzz::writeInput(data + 1, size - 1, suffix);
    if (path.empty()) return 0;

    g_view->showFileFromPath(QString::fromStdString(path));
    // Let a started QMovie decode a few frames, then render the scene once.
    for (int i = 0; i < 4; ++i) {
        QCoreApplication::processEvents();
    }
    (void)g_view->grab();
    // Drop the item (and any running QMovie still holding the file) before the next input.
    g_view->showText(QString());
    QCoreApplication::processEvents();

    unlink(path.c_str());
    return 0;
}

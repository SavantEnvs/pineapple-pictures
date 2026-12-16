// Known-answer checks for the code the fuzz targets reach (upstream ships no tests):
// MetadataModel::setFile on committed images must report the exact EXIF/XMP/IPTC-derived values,
// dimensions and aspect ratio, and GraphicsView::showFileFromPath must size the scene to the image.
// Prints one "PASS <name>" / "FAIL <name>: ..." line per check; mayhem/test.sh counts them.
#include "metadatamodel.h"
#include "graphicsview.h"
#include "graphicsscene.h"
#include "exiv2_state.h"

#include <QApplication>
#include <QAbstractItemModel>
#include <QMap>
#include <cstdio>

static int g_fail = 0;

static void check(const char *name, const QString &got, const QString &want)
{
    if (got == want) {
        printf("PASS %s\n", name);
    } else {
        printf("FAIL %s: got '%s' want '%s'\n", name, qPrintable(got), qPrintable(want));
        ++g_fail;
    }
}

// Flatten the model to {"Section/Property label": value}.
static QMap<QString, QString> flatten(QAbstractItemModel *m)
{
    QMap<QString, QString> out;
    for (int s = 0; s < m->rowCount(); ++s) {
        const QModelIndex sec = m->index(s, 0);
        const QString secName = m->data(sec).toString();
        for (int p = 0; p < m->rowCount(sec); ++p) {
            out.insert(secName + "/" + m->data(m->index(p, 0, sec)).toString(),
                       m->data(m->index(p, 1, sec)).toString());
        }
    }
    return out;
}

static void quiet(QtMsgType, const QMessageLogContext &, const QString &) {}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: %s <tests dir>\n", argv[0]); return 2; }
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qInstallMessageHandler(quiet);
    QApplication app(argc, argv);
    const QString dir = QString::fromLocal8Bit(argv[1]);

    {
        MetadataModel model;
        model.setFile(dir + "/photo.jpg");
        const auto f = flatten(&model);
        check("jpeg.sections", QString::number(static_cast<QAbstractItemModel*>(&model)->rowCount()), "7");
        check("jpeg.camera_maker", f.value("Camera/Camera maker"), "PineappleCam");
        check("jpeg.camera_model", f.value("Camera/Camera model"), "PP-1");
        check("jpeg.fstop", f.value("Camera/F-stop"), "F2.8");
        check("jpeg.author", f.value("Origin/Authors"), "Fuzz Tester");
        check("jpeg.xmp_title", f.value("Description/Title"), "Pineapple Title");
        check("jpeg.comment", f.value("Description/Comments"), "a jpeg comment");
        check("jpeg.dimensions", f.value("Image/Dimensions"), "8 x 6");
        check("jpeg.ratio", f.value("Image/Aspect ratio"), "4 : 3");
        check("jpeg.itemtype", f.value("File/Item type"), "JPEG File");
        check("jpeg.size", f.value("File/Size"), "2.97 KiB");

        // photo.jpg's XMP uses a prefix exiv2 does not know (pp); decoding it registers the
        // namespace globally, and the per-input reset fuzz_metadata runs must remove it again.
        const std::string ppUri = "http://ns.example.com/pp/1.0/";
        check("xmp.ns_registered_by_input", QString::fromStdString(Exiv2::XmpProperties::prefix(ppUri)), "pp");
        ppfuzz::resetExiv2State();
        check("xmp.ns_reset", QString::fromStdString(Exiv2::XmpProperties::prefix(ppUri)), "");

        // After the reset, the same input must give the same model (XMP re-initialises lazily).
        MetadataModel again;
        again.setFile(dir + "/photo.jpg");
        const auto g = flatten(&again);
        check("jpeg.repeat_after_reset", g == f ? "same" : "different", "same");
        ppfuzz::resetExiv2State();
    }
    {
        MetadataModel model;
        model.setFile(dir + "/plain.png");
        const auto f = flatten(&model);
        check("png.dimensions", f.value("Image/Dimensions"), "12 x 4");
        check("png.ratio", f.value("Image/Aspect ratio"), "3 : 1");
        check("png.itemtype", f.value("File/Item type"), "PNG File");
        check("png.no_camera", f.value("Camera/Camera maker"), "");
    }
    {
        MetadataModel model;
        model.setFile(dir + "/anim.gif");
        const auto f = flatten(&model);
        check("gif.frames", f.value("Image/Frame count"), "3");
        check("gif.dimensions", f.value("Image/Dimensions"), "5 x 5");
    }
    {
        GraphicsView view;
        auto *scene = new GraphicsScene(&view);
        view.setScene(scene);
        view.showFileFromPath(dir + "/plain.png");
        check("view.png_rect", QString("%1x%2").arg(scene->sceneRect().width()).arg(scene->sceneRect().height()), "12x4");
        view.showFileFromPath(dir + "/sample.svg");
        check("view.svg_rect", QString("%1x%2").arg(scene->sceneRect().width()).arg(scene->sceneRect().height()), "40x30");
        view.showFileFromPath(dir + "/anim.gif");
        check("view.gif_rect", QString("%1x%2").arg(scene->sceneRect().width()).arg(scene->sceneRect().height()), "5x5");
    }
    return g_fail ? 1 : 0;
}

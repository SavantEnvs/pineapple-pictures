// Fuzzes the image-properties dialog's data source: MetadataModel::setFile(path)
// (app/metadatamodel.cpp) -> QImageReader probing + Exiv2Wrapper (app/exiv2wrapper.cpp:
// libexiv2 ImageFactory::open/readMetadata, per-tag label/value formatting of Exif/IPTC/XMP),
// then walks the model exactly as MetadataDialog's tree view would (index/rowCount/data).
#include "metadatamodel.h"
#include "fuzz_common.h"
#include "exiv2_state.h"

#include <QGuiApplication>
#include <QModelIndex>
#include <QVariant>

static QGuiApplication *g_app;

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
    ppfuzz::setupEnv();
    static int argc = 1;
    static char arg0[] = "fuzz_metadata";
    static char *argv[] = {arg0, nullptr};
    g_app = new QGuiApplication(argc, argv);
    return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    const std::string path = ppfuzz::writeInput(data, size, "");
    if (path.empty()) return 0;

    {
        MetadataModel model;
        model.setFile(QString::fromStdString(path));

        QAbstractItemModel *m = &model;
        size_t sink = 0;
        const int sections = m->rowCount();
        for (int s = 0; s < sections; ++s) {
            const QModelIndex sec = m->index(s, 0);
            sink += m->data(sec).toString().size();
            const int props = m->rowCount(sec);
            for (int p = 0; p < props; ++p) {
                for (int c = 0; c < m->columnCount(sec); ++c) {
                    const QModelIndex idx = m->index(p, c, sec);
                    sink += m->data(idx).toString().size();
                    (void)m->parent(idx);
                }
            }
        }
        (void)sink;
    }

    // XMP namespaces the input registered are process-global: drop them so the next input starts
    // from exiv2's built-in namespace table (see exiv2_state.h).
    ppfuzz::resetExiv2State();
    unlink(path.c_str());
    return 0;
}

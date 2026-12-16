// SPDX-License-Identifier: GPL-3.0-only
#include "Artwork.h"
#include "Application.h"
#include "BuildConfig.h"
#include "Fetch.h"

#include <QBoxLayout>
#include <QBuffer>
#include <QCryptographicHash>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFutureWatcher>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QQueue>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QSettings>
#include <QtConcurrentRun>

namespace BlueGoose {
namespace {
constexpr int maxImage = 12 * 1024 * 1024;
QString folder(const Pack& p)
{
    return QDir(APPLICATION->dataRoot()).filePath("pack-art/" + p.key() + "/");
}
QString role(bool logo)
{
    return logo ? "logo" : "background";
}
QString selection(const Pack& p, bool logo)
{
    return QSettings(folder(p) + "choices.ini", QSettings::IniFormat).value(role(logo), "default").toString();
}
QUrl defaultUrl(const Pack& p, bool logo)
{
    if (logo)
        return p.logo;
    if (!p.background.isEmpty())
        return p.background;
    QSettings settings(folder(p) + "choices.ini", QSettings::IniFormat);
    if (settings.contains("gallery") && settings.value("gallery").toString() != p.provider + "/" + p.project)
        return {};
    return QUrl(settings.value("first").toString());
}
QString localPath(const Pack& p, bool logo, const QString& choice)
{
    if (choice == "none")
        return {};
    auto name = choice;
    if (choice == "default") {
        if (logo && !p.legacy.isEmpty())
            return QDir(APPLICATION->dataRoot()).filePath("pack-logos/" + p.legacy + ".png");
        name = defaultUrl(p, logo).toString();
    }
    if (name.isEmpty())
        return {};
    return folder(p) + role(logo) + "-" + packKey(name) + ".png";
}

QImage decode(QByteArray data, QSize bounds)
{
    QBuffer buffer(&data);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    reader.setAutoTransform(true);
    static const QList<QByteArray> formats{ "png", "jpeg", "webp", "bmp" };
    if (!formats.contains(reader.format()))
        return {};
    const auto size = reader.size();
    if (size.isEmpty() || size.width() > 16384 || size.height() > 16384 || qint64(size.width()) * size.height() > 32000000)
        return {};
    if (size.width() > bounds.width() || size.height() > bounds.height())
        reader.setScaledSize(size.scaled(bounds, Qt::KeepAspectRatio).expandedTo(QSize(1, 1)));
    return reader.read();
}
QSize bounds(bool logo)
{
    return logo ? QSize(1320, 465) : QSize(2560, 1440);
}
bool store(const QString& path, const QImage& image)
{
    QSaveFile out(path);
    return !image.isNull() && QDir().mkpath(QFileInfo(path).absolutePath()) && out.open(QIODevice::WriteOnly) && image.save(&out, "PNG") &&
           out.commit();
}

void download(const QUrl& url, QSize size, QObject* owner, std::function<void(QImage)> done)
{
    fetch(
        url, owner,
        [=](QByteArray data, QString error) {
            if (!error.isEmpty())
                return done({});
            auto* watcher = new QFutureWatcher<QImage>(owner);
            QObject::connect(watcher, &QFutureWatcher<QImage>::finished, owner, [=] {
                watcher->deleteLater();
                done(watcher->result());
            });
            watcher->setFuture(QtConcurrent::run(decode, data, size));
        },
        maxImage);
}

void requestGallery(const Pack& p, QObject* owner, std::function<void(QList<GalleryImage>, QString)> done)
{
    static const QRegularExpression id(R"(^[a-zA-Z0-9_-]{1,128}\z)");
    if (!id.match(p.project).hasMatch() || (p.provider != "modrinth" && p.provider != "curseforge"))
        return done({}, {});
    QUrl url((p.provider == "modrinth" ? BuildConfig.MODRINTH_PROD_URL + "/project/" : BuildConfig.FLAME_BASE_URL + "/mods/") + p.project);
    fetch(url, owner, [=](QByteArray bytes, QString error) { done(galleryImages(p.provider, bytes), error); }, 4 * 1024 * 1024, true);
}
}  // namespace

QList<GalleryImage> galleryImages(const QString& provider, const QByteArray& bytes)
{
    const auto obj = QJsonDocument::fromJson(bytes).object();
    const bool curse = provider == "curseforge";
    const auto gallery = curse ? obj["data"].toObject()["screenshots"].toArray() : obj["gallery"].toArray();
    QList<GalleryImage> images;
    for (const auto& value : gallery) {
        const auto entry = value.toObject();
        QUrl url(entry["url"].toString(), QUrl::StrictMode);
        QUrl thumb(entry["thumbnailUrl"].toString(), QUrl::StrictMode);
        if (!validUrl(url))
            continue;
        images.append({ url, validUrl(thumb) ? thumb : url });
        if (images.size() == 256)
            break;
    }
    return images;
}

QString artPath(const Pack& pack, bool logo)
{
    return localPath(pack, logo, selection(pack, logo));
}

namespace {
// Bound both network transfers and image decoding, even for large imports.
// Destroying the page discards pending work and cancels outstanding requests.
class CoverQueue final : public QObject {
    struct Job {
        int row;
        bool logo;
        QUrl url;
        QString path;
    };
    QList<Pack> packs;
    QQueue<Job> jobs;
    QSet<int> requested;
    int active = 0;
    std::function<void(int)> refresh;
    void complete()
    {
        --active;
        runNext();
    }

    void runNext()
    {
        while (active < 3 && !jobs.isEmpty()) {
            const auto job = jobs.dequeue();
            if (job.url.isEmpty()) {
                ++active;
                const auto pack = packs.at(job.row);
                requestGallery(pack, this, [this, job, pack](QList<GalleryImage> images, QString error) {
                    if (error.isEmpty() && !images.isEmpty()) {
                        const auto url = images.first().url;
                        QSettings settings(folder(pack) + "choices.ini", QSettings::IniFormat);
                        settings.setValue("gallery", pack.provider + "/" + pack.project);
                        settings.setValue("first", url.toString());
                        const auto path = localPath(pack, false, url.toString());
                        if (QFile::exists(path))
                            refresh(job.row);
                        else
                            jobs.prepend({ job.row, false, url, path });
                    }
                    complete();
                });
                continue;
            }
            if (QFile::exists(job.path))
                continue;
            ++active;
            fetch(
                job.url, this,
                [this, job](QByteArray data, QString error) {
                    if (!error.isEmpty())
                        return complete();
                    auto* writer = new QFutureWatcher<bool>(this);
                    connect(writer, &QFutureWatcher<bool>::finished, this, [this, job, writer] {
                        writer->deleteLater();
                        if (writer->result())
                            refresh(job.row);
                        complete();
                    });
                    writer->setFuture(QtConcurrent::run([job, data] { return store(job.path, decode(data, bounds(job.logo))); }));
                },
                maxImage);
        }
    }

   public:
    CoverQueue(const QList<Pack>& entries, QObject* owner, std::function<void(int)> notify)
        : QObject(owner), packs(entries), refresh(std::move(notify))
    {}

    void request(int row, bool featured)
    {
        const auto& pack = packs.at(row);
        for (bool logo : { false, true }) {
            const int layer = row * 2 + int(logo);
            if ((logo && !featured) || requested.contains(layer))
                continue;
            requested.insert(layer);
            const auto choice = selection(pack, logo);
            const auto url = choice == "default" ? defaultUrl(pack, logo) : QUrl(choice);
            if (!logo && choice == "default" && url.isEmpty() && !pack.project.isEmpty()) {
                jobs.enqueue({ row, false, {}, {} });
            } else if (validUrl(url)) {
                const auto path = localPath(pack, logo, choice);
                if (!path.isEmpty() && !QFile::exists(path))
                    jobs.enqueue({ row, logo, url, path });
            }
        }
        runNext();
    }
};
}  // namespace

RequestArt artworkLoader(const QList<Pack>& packs, QObject* owner, std::function<void(int)> refresh)
{
    auto* queue = new CoverQueue(packs, owner, std::move(refresh));
    return [queue](int row, bool featured) { queue->request(row, featured); };
}

namespace {
class ArtDialog final : public QDialog {
    Pack pack;
    QListWidget* list;
    QPushButton* useButtons[2];
    QLabel* preview[2];
    QLabel* info;
    QList<GalleryImage> images;
    QString choices[2];
    QImage uploads[2];
    int next = 0;
    int pending = 0;
    bool failed = false;

    void previewNext()
    {
        if (next >= images.size())
            return;
        int row = next++;
        download(images[row].thumbnail, QSize(320, 180), this, [this, row](const QImage& image) {
            if (!image.isNull())
                list->item(row)->setIcon(QPixmap::fromImage(image));
            if (effective(0) == images[row].url.toString() || effective(1) == images[row].url.toString())
                mark();
            previewNext();
        });
    }
    QString effective(int index) const
    {
        if (choices[index] != "default")
            return choices[index];
        if (index)
            return pack.logo.toString();
        if (!pack.background.isEmpty())
            return pack.background.toString();
        return images.isEmpty() ? QString() : images.front().url.toString();
    }
    void mark()
    {
        for (int i = 0; i < images.size(); ++i) {
            QStringList tags;
            for (int layer : { 0, 1 })
                if (images[i].url.toString() == effective(layer))
                    tags << (layer ? tr("Logo") : tr("Cover"));
            list->item(i)->setText(tags.isEmpty() ? tr("Image %1").arg(i + 1) : tags.join(" + "));
        }
        for (int layer : { 0, 1 }) {
            QPixmap image;
            auto selected = effective(layer);
            if (selected.startsWith("upload-") && !uploads[layer].isNull())
                image = QPixmap::fromImage(uploads[layer]);
            else if (!selected.isEmpty() && selected != "none") {
                auto path = localPath(
                    pack, layer,
                    choices[layer] == "default" && !images.isEmpty() && !layer && pack.background.isEmpty() ? selected : choices[layer]);
                if (QFile::exists(path))
                    image.load(path);
                if (image.isNull())
                    for (int i = 0; i < images.size(); ++i)
                        if (images[i].url.toString() == selected)
                            image = list->item(i)->icon().pixmap(180, 80);
            }
            if (!image.isNull())
                preview[layer]->setPixmap(image.scaled(200, 80, Qt::KeepAspectRatio, Qt::SmoothTransformation));
            else
                preview[layer]->setText(layer ? tr("No logo") : tr("No background"));
        }
        auto describe = [this](int layer) {
            const QString value = effective(layer);
            if (value == "none" || value.isEmpty())
                return tr("None");
            if (value.startsWith("upload-"))
                return tr("Uploaded file");
            for (int i = 0; i < images.size(); ++i)
                if (images[i].url.toString() == value)
                    return tr("Image %1").arg(i + 1);
            return tr("Publisher artwork");
        };
        info->setText(tr("Background — %1      Logo — %2").arg(describe(0), describe(1)));
    }
    void choose(int layer, int row)
    {
        if (row < 0 || row >= images.size())
            return;
        const auto url = images[row].url.toString();
        choices[layer] = effective(layer) == url ? "none" : url;
        mark();
    }
    void upload(int layer)
    {
        auto path = QFileDialog::getOpenFileName(this, tr("Choose artwork"), {}, tr("Images (*.png *.jpg *.jpeg *.webp *.bmp)"));
        if (path.isEmpty())
            return;
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly) || file.size() > maxImage)
            return warn();
        auto data = file.read(maxImage + 1);
        auto image = decode(data, bounds(layer));
        if (image.isNull())
            return warn();
        uploads[layer] = image;
        choices[layer] = "upload-" + QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
        mark();
    }
    void warn()
    {
        QMessageBox::warning(this, tr("Artwork"), tr("Could not read or save that image. Try a PNG, JPEG, WebP or BMP up to 12 MiB."));
    }
    void finish()
    {
        if (--pending)
            return;
        setEnabled(true);
        if (failed)
            return warn();
        QSettings settings(folder(pack) + "choices.ini", QSettings::IniFormat);
        if (!images.isEmpty()) {
            settings.setValue("first", images.front().url.toString());
            settings.setValue("gallery", pack.provider + "/" + pack.project);
        }
        for (int layer : { 0, 1 })
            settings.setValue(role(layer), choices[layer]);
        settings.sync();
        if (settings.status() != QSettings::NoError)
            return warn();
        accept();
    }
    void save()
    {
        failed = false;
        pending = 1;
        setEnabled(false);
        for (int layer : { 0, 1 }) {
            auto choice = choices[layer];
            auto path = localPath(pack, layer, choice);
            if (!layer && choice == "default" && pack.background.isEmpty() && !images.isEmpty())
                path = localPath(pack, false, images.front().url.toString());
            if (choice == "none" || path.isEmpty() || QFile::exists(path))
                continue;
            if (choice != "default" && choice == selection(pack, layer))
                continue;
            if (choice.startsWith("upload-")) {
                if (!store(path, uploads[layer]))
                    failed = true;
            } else if (validUrl(QUrl(effective(layer)))) {
                ++pending;
                download(QUrl(effective(layer)), bounds(layer), this, [this, path, choice](const QImage& image) {
                    // An unavailable publisher image must not block an independent upload.
                    if (!store(path, image) && choice != "default")
                        failed = true;
                    finish();
                });
            }
        }
        finish();
    }

   public:
    ArtDialog(Pack p, QWidget* parent) : QDialog(parent), pack(std::move(p))
    {
        setWindowTitle(tr("Artwork — %1").arg(pack.title));
        resize(660, 470);
        for (int layer : { 0, 1 })
            choices[layer] = selection(pack, layer);
        auto* layout = new QVBoxLayout(this);
        auto* hint = new QLabel(tr("Click to toggle the background. Right-click to toggle the logo. Your Prism icon stays the same."));
        hint->setWordWrap(true);
        layout->addWidget(hint);
        list = new QListWidget;
        list->setViewMode(QListView::IconMode);
        list->setMovement(QListView::Static);
        list->setResizeMode(QListView::Adjust);
        list->setSelectionMode(QAbstractItemView::NoSelection);
        list->setIconSize(QSize(160, 90));
        list->setGridSize(QSize(190, 125));
        list->setContextMenuPolicy(Qt::CustomContextMenu);
        layout->addWidget(list, 1);
        connect(list, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) { choose(0, list->row(item)); });
        connect(list, &QWidget::customContextMenuRequested, this, [this](const QPoint& pos) { choose(1, list->row(list->itemAt(pos))); });
        auto* previews = new QHBoxLayout;
        layout->addLayout(previews);
        for (int layer : { 0, 1 }) {
            preview[layer] = new QLabel;
            preview[layer]->setAlignment(Qt::AlignCenter);
            preview[layer]->setMinimumHeight(84);
            preview[layer]->setStyleSheet("background: #12354d; color: #d2ebfa; border-radius: 6px;");
            previews->addWidget(preview[layer], 1);
        }
        info = new QLabel;
        layout->addWidget(info);
        for (int layer : { 0, 1 }) {
            auto* row = new QHBoxLayout;
            layout->addLayout(row);
            auto add = [&](QString text, auto slot) {
                auto* b = new QPushButton(text);
                b->setAutoDefault(false);
                row->addWidget(b);
                connect(b, &QPushButton::clicked, this, slot);
                return b;
            };
            useButtons[layer] =
                add(layer ? tr("Use as logo") : tr("Use as background"), [this, layer] { choose(layer, list->currentRow()); });
            add(layer ? tr("Upload logo…") : tr("Upload background…"), [this, layer] { upload(layer); });
            add(layer ? tr("Remove logo") : tr("Remove background"), [this, layer] {
                choices[layer] = "none";
                mark();
            });
            add(tr("Reset"), [this, layer] {
                choices[layer] = "default";
                mark();
            });
        }
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::accepted, this, &ArtDialog::save);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        mark();
        info->setText(tr("Loading artwork…"));
        requestGallery(pack, this, [this, hint](QList<GalleryImage> gallery, QString error) {
            images = gallery;
            if (images.isEmpty()) {
                list->hide();
                for (auto* b : useButtons)
                    b->hide();
                resize(600, 300);
                hint->setText(error.isEmpty() ? tr("No gallery images. Choose local artwork or leave it blank.")
                                              : tr("Gallery unavailable. You can still use local artwork."));
            }
            for (int i = 0; i < images.size(); ++i)
                list->addItem(tr("Image %1").arg(i + 1));
            mark();
            for (int i = 0; i < 3; ++i)
                previewNext();
        });
    }
};
}  // namespace

bool editArtwork(const Pack& pack, QWidget* parent)
{
    return ArtDialog(pack, parent).exec() == QDialog::Accepted;
}
}  // namespace BlueGoose

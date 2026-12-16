// SPDX-License-Identifier: GPL-3.0-only
#include "Artwork.h"
#include "Application.h"
#include "BuildConfig.h"
#include "Fetch.h"
#include "OfficialPack.h"
#include "minecraft/MinecraftInstance.h"

#include <QBoxLayout>
#include <QBuffer>
#include <QCryptographicHash>
#include <QDateTime>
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
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTabWidget>
#include <QtConcurrentRun>
#include <utility>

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
    if (p.provider.isEmpty() && !p.instance.isEmpty()) {
        QList<GalleryImage> entries;
        const auto urls = QSettings(folder(p) + "choices.ini", QSettings::IniFormat).value("projectImages").toStringList();
        for (const auto& value : urls) {
            const QUrl url(value, QUrl::StrictMode);
            if (validUrl(url))
                entries.append({ url, url });
        }
        return done(entries, {});
    }
    static const QRegularExpression id(R"(^[a-zA-Z0-9_-]{1,128}\z)");
    if (!id.match(p.project).hasMatch())
        return done({}, {});
    QString endpoint;
    if (p.provider == "modrinth")
        endpoint = BuildConfig.MODRINTH_PROD_URL + "/project/";
    else if (p.provider == "curseforge")
        endpoint = BuildConfig.FLAME_BASE_URL + "/mods/";
    else if (p.provider == "ftb")
        endpoint = BuildConfig.FTB_API_BASE_URL + "/modpack/";
    else
        return done({}, {});
    const QUrl url(endpoint + p.project);
    fetch(url, owner, [=](QByteArray bytes, QString error) { done(galleryImages(p.provider, bytes), error); }, 4 * 1024 * 1024, true);
}
}  // namespace

QList<GalleryImage> galleryImages(const QString& provider, const QByteArray& bytes)
{
    const auto obj = QJsonDocument::fromJson(bytes).object();
    QJsonArray gallery;
    if (provider == "curseforge")
        gallery = obj["data"].toObject()["screenshots"].toArray();
    else if (provider == "modrinth")
        gallery = obj["gallery"].toArray();
    else if (provider == "ftb")
        gallery = obj["art"].toArray();
    QList<GalleryImage> images;
    QSet<QUrl> seen;
    for (const auto& value : gallery) {
        const auto entry = value.toObject();
        if (provider == "ftb") {
            const auto type = entry["type"].toString();
            if (type != "splash" && type != "screenshot" && type != "banner")
                continue;
        }
        QUrl url(entry["url"].toString(), QUrl::StrictMode);
        QUrl thumb(entry["thumbnailUrl"].toString(), QUrl::StrictMode);
        if (!validUrl(url) || seen.contains(url))
            continue;
        seen.insert(url);
        images.append({ url, validUrl(thumb) ? thumb : url });
        if (images.size() == 256)
            break;
    }
    return images;
}

QFileInfoList screenshotFiles(const QString& gameRoot)
{
    const auto path = QDir(gameRoot).filePath("screenshots");
    if (gameRoot.isEmpty() || QFileInfo(path).isSymLink())
        return {};
    return QDir(path).entryInfoList({ "*.png", "*.jpg", "*.jpeg", "*.webp", "*.bmp" }, QDir::Files | QDir::Readable | QDir::NoSymLinks,
                                    QDir::Time);
}

// Technic returns the images during browsing but does not create a managed
// provider instance. Keep these public links with the local artwork choices.
void rememberTechnicImages(const Pack& pack, const QList<QUrl>& images)
{
    if (pack.instance.isEmpty() || !pack.provider.isEmpty())
        return;
    static const QRegularExpression timestamp("^[0-9]{1,20}$");
    QStringList urls;
    for (auto url : images) {
        if (url.host() == "cdn.technicpack.net" && timestamp.match(url.query()).hasMatch())
            url.setQuery(QString());
        if (validUrl(url) && !urls.contains(url.toString()))
            urls.append(url.toString());
    }
    if (!urls.isEmpty()) {
        QSettings settings(folder(pack) + "choices.ini", QSettings::IniFormat);
        settings.setValue("projectImages", urls);
        settings.setValue("first", urls.first());
    }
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
// A large instance can contain years of screenshots. Only request thumbnails as
// they enter the viewport, with the same work limit for both sources.
class ThumbnailDelegate final : public QStyledItemDelegate {
   public:
    explicit ThumbnailDelegate(QListWidget* view, std::function<void(int)> request) : QStyledItemDelegate(view), request(std::move(request))
    {}

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        request(index.row());
        QStyledItemDelegate::paint(painter, option, index);
    }

   private:
    std::function<void(int)> request;
};

QString screenshotId(const QFileInfo& file)
{
    return "shot-" +
           packKey(file.fileName() + "/" + QString::number(file.size()) + "/" + QString::number(file.lastModified().toMSecsSinceEpoch()));
}

QImage readScreenshot(const QString& filename, const QString& id, QSize size)
{
    QFile file(filename);
    const QFileInfo info(file);
    if (!info.isFile() || info.isSymLink() || QFileInfo(info.absolutePath()).isSymLink() || info.size() > maxImage ||
        screenshotId(info) != id || !file.open(QIODevice::ReadOnly))
        return {};
    return decode(file.read(maxImage + 1), size);
}

class ArtDialog final : public QDialog {
    Pack pack;
    QTabWidget* tabs;
    QListWidget* list;
    QListWidget* shots;
    QPushButton* useButtons[2];
    QLabel* preview[2];
    QLabel* info;
    QList<GalleryImage> images;
    QString choices[2];
    QImage uploads[2];
    QHash<QString, QListWidgetItem*> items;
    QHash<QString, QString> files;
    QSet<QListWidgetItem*> loading;
    QQueue<QListWidgetItem*> recent;
    QSet<QListWidgetItem*> marked;
    int pending = 0;
    bool failed = false;

    void thumbnail(QListWidget* view, int row)
    {
        auto* item = view->item(row);
        if (!item || !item->flags().testFlag(Qt::ItemIsEnabled) || !item->icon().isNull() || loading.size() >= 3 || loading.contains(item))
            return;
        loading.insert(item);
        const auto key = item->data(Qt::UserRole).toString();
        auto done = [this, item, key](const QImage& image) {
            loading.remove(item);
            if (image.isNull()) {
                item->setText(tr("Unavailable"));
                item->setFlags(Qt::NoItemFlags);
                marked.remove(item);
                updateButtons();
                item->setIcon(style()->standardIcon(QStyle::SP_MessageBoxWarning));
            } else {
                item->setIcon(QPixmap::fromImage(image));
                recent.enqueue(item);
                // All visible tiles must fit, including when maximized on a large monitor.
                const auto* view = currentList();
                const int columns = view->width() / view->gridSize().width() + 2;
                const int rows = view->height() / view->gridSize().height() + 2;
                while (recent.size() > qMax(96, 2 * columns * rows))
                    recent.dequeue()->setIcon({});
                if (effective(0) == key || effective(1) == key)
                    mark();
            }
            currentList()->viewport()->update();
        };
        const QSize size(320, 180);
        if (view == list)
            return download(images.at(row).thumbnail, size, this, done);
        auto* watcher = new QFutureWatcher<QImage>(this);
        connect(watcher, &QFutureWatcher<QImage>::finished, this, [watcher, done] {
            watcher->deleteLater();
            done(watcher->result());
        });
        watcher->setFuture(QtConcurrent::run(readScreenshot, files.value(key), key, size));
    }

    QListWidget* currentList() const { return tabs->currentIndex() == 0 ? list : shots; }

    void updateButtons()
    {
        auto* item = currentList()->currentItem();
        for (auto* b : useButtons)
            b->setEnabled(item && item->flags().testFlag(Qt::ItemIsEnabled));
    }

    QListWidget* addTab(const QString& title, QLabel*& message)
    {
        auto* page = new QWidget;
        auto* layout = new QVBoxLayout(page);
        layout->setContentsMargins(0, 0, 0, 0);
        auto* view = new QListWidget;
        view->setViewMode(QListView::IconMode);
        view->setMovement(QListView::Static);
        view->setResizeMode(QListView::Adjust);
        view->setSelectionMode(QAbstractItemView::NoSelection);
        view->setIconSize(QSize(160, 90));
        view->setGridSize(QSize(190, 125));
        view->setUniformItemSizes(true);
        view->setContextMenuPolicy(Qt::CustomContextMenu);
        view->setItemDelegate(new ThumbnailDelegate(view, [this, view](int row) { thumbnail(view, row); }));
        view->hide();
        layout->addWidget(view);
        message = new QLabel(tr("Loading…"));
        message->setAlignment(Qt::AlignCenter);
        message->setWordWrap(true);
        layout->addWidget(message);
        tabs->addTab(page, title);
        connect(view, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) { choose(0, item); });
        connect(view, &QWidget::customContextMenuRequested, this, [this, view](const QPoint& pos) { choose(1, view->itemAt(pos)); });
        connect(view, &QListWidget::currentItemChanged, this, &ArtDialog::updateButtons);
        return view;
    }

    void addItem(QListWidget* view, const QString& key, const QString& title)
    {
        auto* item = new QListWidgetItem(title, view);
        // Keep the tile height stable before the first thumbnail is decoded.
        item->setSizeHint(view->gridSize() - QSize(6, 6));
        item->setData(Qt::UserRole, key);
        item->setData(Qt::UserRole + 1, title);
        item->setToolTip(title);
        items.insert(key, item);
    }

    void loadScreenshots(const QString& gameRoot, QLabel* message)
    {
        auto* watcher = new QFutureWatcher<QFileInfoList>(this);
        connect(watcher, &QFutureWatcher<QFileInfoList>::finished, this, [this, watcher, message] {
            watcher->deleteLater();
            const auto entries = watcher->result();
            for (const auto& file : entries) {
                const auto key = screenshotId(file);
                files.insert(key, file.absoluteFilePath());
                addItem(shots, key, file.fileName());
            }
            if (entries.isEmpty()) {
                message->setText(tr("No screenshots yet. Take one in this instance, then reopen Artwork."));
            } else {
                tabs->setTabText(1, tr("My screenshots (%1)").arg(entries.size()));
                message->hide();
                shots->show();
                mark();
            }
        });
        watcher->setFuture(QtConcurrent::run(screenshotFiles, gameRoot));
    }
    QString effective(int index) const
    {
        if (choices[index] != "default")
            return choices[index];
        if (index)
            return pack.logo.toString();
        if (!pack.background.isEmpty())
            return pack.background.toString();
        return images.isEmpty() ? defaultUrl(pack, false).toString() : images.front().url.toString();
    }
    void mark()
    {
        for (auto* item : std::as_const(marked))
            item->setText(item->data(Qt::UserRole + 1).toString());
        marked.clear();
        for (int layer : { 0, 1 }) {
            const auto selected = effective(layer);
            auto* item = items.value(selected);
            if (item && item->flags().testFlag(Qt::ItemIsEnabled)) {
                item->setText(marked.contains(item) ? tr("Cover + Logo") : layer ? tr("Logo") : tr("Cover"));
                marked.insert(item);
            }
            QPixmap image;
            if (selected.startsWith("upload-") && !uploads[layer].isNull())
                image = QPixmap::fromImage(uploads[layer]);
            else if (item && !item->icon().isNull() && item->flags().testFlag(Qt::ItemIsEnabled))
                image = item->icon().pixmap(200, 80);
            else if (!selected.isEmpty() && selected != "none") {
                const auto path = localPath(
                    pack, layer,
                    choices[layer] == "default" && !images.isEmpty() && !layer && pack.background.isEmpty() ? selected : choices[layer]);
                if (QFile::exists(path))
                    image.load(path);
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
            if (value.startsWith("shot-"))
                return tr("Screenshot");
            if (auto* item = items.value(value))
                return item->data(Qt::UserRole + 1).toString();
            return tr("Publisher artwork");
        };
        info->setText(tr("Background — %1      Logo — %2").arg(describe(0), describe(1)));
    }
    void choose(int layer, QListWidgetItem* item)
    {
        if (!item || !item->flags().testFlag(Qt::ItemIsEnabled))
            return;
        const auto value = item->data(Qt::UserRole).toString();
        choices[layer] = effective(layer) == value ? "none" : value;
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
        const auto imageBytes = file.read(maxImage + 1);
        auto image = decode(imageBytes, bounds(layer));
        if (image.isNull())
            return warn();
        uploads[layer] = image;
        choices[layer] = "upload-" + QString::fromLatin1(QCryptographicHash::hash(imageBytes, QCryptographicHash::Sha256).toHex());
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
            } else if (files.contains(choice)) {
                ++pending;
                auto* writer = new QFutureWatcher<bool>(this);
                connect(writer, &QFutureWatcher<bool>::finished, this, [this, writer] {
                    writer->deleteLater();
                    if (!writer->result())
                        failed = true;
                    finish();
                });
                writer->setFuture(QtConcurrent::run([path, file = files.value(choice), choice, layer] {
                    return store(path, readScreenshot(file, choice, bounds(layer)));
                }));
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
        resize(680, 565);
        for (int layer : { 0, 1 })
            choices[layer] = selection(pack, layer);
        auto* layout = new QVBoxLayout(this);
        auto* hint = new QLabel(tr("Click to toggle the background. Right-click to toggle the logo. Your instance icon stays the same."));
        hint->setWordWrap(true);
        layout->addWidget(hint);
        tabs = new QTabWidget;
        layout->addWidget(tabs, 1);
        QLabel *galleryMessage, *shotMessage;
        list = addTab(tr("Project images"), galleryMessage);
        shots = addTab(tr("My screenshots"), shotMessage);
        list->setObjectName("projectImages");
        shots->setObjectName("instanceScreenshots");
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
                add(layer ? tr("Use as logo") : tr("Use as background"), [this, layer] { choose(layer, currentList()->currentItem()); });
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
        connect(tabs, &QTabWidget::currentChanged, this, &ArtDialog::updateButtons);
        updateButtons();
        auto* instance = installed(pack);
        const bool hasProject =
            (!pack.project.isEmpty() && !pack.provider.isEmpty()) ||
            (!pack.instance.isEmpty() && QSettings(folder(pack) + "choices.ini", QSettings::IniFormat).contains("projectImages"));
        tabs->setTabVisible(0, hasProject);
        tabs->setTabVisible(1, instance != nullptr);
        if (instance) {
            loadScreenshots(instance->gameRoot(), shotMessage);
            if (!hasProject || choices[0].startsWith("shot-"))
                tabs->setCurrentIndex(1);
        } else if (!hasProject) {
            tabs->hide();
            for (auto* b : useButtons)
                b->hide();
            resize(600, 300);
        }
        if (hasProject)
            requestGallery(pack, this, [this, galleryMessage](QList<GalleryImage> gallery, QString error) {
                images = std::move(gallery);
                if (images.isEmpty()) {
                    galleryMessage->setText(error.isEmpty() ? tr("This project has no gallery images.")
                                                            : tr("Gallery unavailable. You can still use local artwork."));
                } else {
                    tabs->setTabText(0, tr("Project images (%1)").arg(images.size()));
                    for (int i = 0; i < images.size(); ++i)
                        addItem(list, images[i].url.toString(), tr("Image %1").arg(i + 1));
                    galleryMessage->hide();
                    list->show();
                }
                mark();
            });
    }
};
}  // namespace

bool editArtwork(const Pack& pack, QWidget* parent)
{
    return ArtDialog(pack, parent).exec() == QDialog::Accepted;
}
}  // namespace BlueGoose

// SPDX-License-Identifier: GPL-3.0-only
#include "PackHome.h"
#include <QCheckBox>
#include <QClipboard>
#include <QDialogButtonBox>
#include <QDragEnterEvent>
#include <QFormLayout>
#include <QInputDialog>
#include <QLineEdit>
#include <QListWidget>
#include <QMimeData>
#include <QProgressDialog>
#include <QSettings>
#include <algorithm>
#include "Application.h"
#include "Artwork.h"
#include "Fetch.h"
#include "InstanceList.h"
#include "OfficialPack.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/launch/MinecraftTarget.h"
#include "ui/themes/ThemeManager.h"

#include <QAbstractButton>
#include <QBoxLayout>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QImageReader>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPixmapCache>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>

using namespace BlueGoose;

namespace {
void cover(QPainter& p, QRect box, const QPixmap& image)
{
    if (image.isNull() || box.isEmpty())
        return;
    auto size = image.size().scaled(box.size(), Qt::KeepAspectRatioByExpanding);
    QRectF source((size.width() - box.width()) / 2., (size.height() - box.height()) / 2., box.width(), box.height());
    const qreal scale = qreal(image.width()) / size.width();
    p.drawPixmap(box, image, QRectF(source.topLeft() * scale, source.size() * scale));
}

QPixmap imageFor(const Pack& pack, bool logo, bool thumbnail = false)
{
    if (pack.title.isEmpty() && !logo)
        return QPixmap(":/bluegoose/welcome.jpg");
    const auto path = artPath(pack, logo);
    if (path.isEmpty() || !QFile::exists(path))
        return {};
    QPixmap result;
    const QString key = path + (thumbnail ? "#thumb" : "#large");
    if (QPixmapCache::find(key, &result))
        return result;
    QImageReader reader(path);
    auto size = reader.size();
    if (size.isEmpty())
        return {};
    if (thumbnail)
        reader.setScaledSize(size.scaled(184, 112, Qt::KeepAspectRatio));
    result = QPixmap::fromImageReader(&reader);
    if (!result.isNull())
        QPixmapCache::insert(key, result);
    return result;
}

class Logo final : public QWidget {
   public:
    explicit Logo(const Pack& pack)
    {
        setMinimumHeight(125);
        setMaximumHeight(155);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setPack(pack);
    }
    void setPack(const Pack& pack)
    {
        m_pack = pack;
        m_image = imageFor(pack, true);
        setAccessibleName(pack.title + QObject::tr(" logo"));
        update();
    }

   protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        if (m_image.isNull()) {
            auto f = font();
            f.setBold(true);
            f.setPixelSize(32);
            painter.setFont(f);
            painter.setPen(Qt::white);
            painter.drawText(rect(), Qt::AlignVCenter | Qt::TextWordWrap, m_pack.title);
            return;
        }
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        const auto target = m_image.size().scaled(size().boundedTo(QSize(440, height())), Qt::KeepAspectRatio);
        painter.drawPixmap(QRect(QPoint(0, (height() - target.height()) / 2), target), m_image);
    }

   private:
    Pack m_pack;
    QPixmap m_image;
};

class Landscape final : public QWidget {
   public:
    explicit Landscape(const Pack& pack) : m_image(imageFor(pack, false)) {}
    void setPack(const Pack& pack)
    {
        m_image = imageFor(pack, false);
        update();
    }

   protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        QPainterPath path;
        path.addRoundedRect(rect(), 14, 14);
        p.setClipPath(path);
        p.fillRect(rect(), QColor("#12354d"));
        cover(p, rect(), m_image);
        QLinearGradient shade(rect().bottomLeft(), rect().topRight());
        shade.setColorAt(0, QColor(3, 15, 26, 239));
        shade.setColorAt(.47, QColor(4, 20, 31, 141));
        shade.setColorAt(1, QColor(4, 20, 31, 0));
        p.fillRect(rect(), shade);
    }

   private:
    QPixmap m_image;
};

class PackRow final : public QAbstractButton {
   public:
    void refresh()
    {
        m_image = imageFor(m_pack, false, true);
        update();
    }
    std::function<void()> firstPaint;
    PackRow(const Pack& pack, QString source, bool available) : m_pack(pack), m_source(std::move(source)), m_available(available)
    {
        setText(pack.title);
        setAccessibleDescription(m_source);
        setToolTip(m_source.toHtmlEscaped());
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
        setMinimumHeight(72);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

   protected:
    void paintEvent(QPaintEvent*) override
    {
        if (firstPaint) {
            auto request = std::exchange(firstPaint, {});
            m_image = imageFor(m_pack, false, true);
            request();
        }
        QPainter p(this);
        p.setRenderHints(QPainter::SmoothPixmapTransform | QPainter::Antialiasing);
        const auto colors = QApplication::palette();
        p.setBrush(underMouse() || hasFocus() ? colors.button() : colors.alternateBase());
        p.setPen(hasFocus() ? colors.highlight().color() : colors.mid().color());
        p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 9, 9);
        const QRect thumb(9, 8, 92, height() - 16);
        p.save();
        QPainterPath path;
        path.addRoundedRect(thumb, 5, 5);
        p.setClipPath(path);
        p.fillRect(thumb, QColor("#174766"));
        if (m_available)
            p.setOpacity(.48);
        cover(p, thumb, m_image);
        if (m_image.isNull()) {
            p.setPen(Qt::white);
            p.drawText(thumb, Qt::AlignCenter, m_pack.title.left(1).toUpper());
        }
        p.restore();
        auto font = p.font();
        if (m_available) {
            font.setPixelSize(12);
            p.setFont(font);
            p.setPen(colors.text().color());
            p.drawText(rect().adjusted(0, 0, -38, 0), Qt::AlignRight | Qt::AlignVCenter, tr("Not installed"));
            p.setOpacity(.68);
        }
        const int space = width() - 151 - (m_available ? 18 + p.fontMetrics().horizontalAdvance(tr("Not installed")) : 0);
        font.setPixelSize(16);
        font.setBold(true);
        p.setFont(font);
        p.setPen(colors.text().color());
        p.drawText(QRect(118, 10, space, 26), Qt::AlignVCenter, p.fontMetrics().elidedText(m_pack.title, Qt::ElideRight, space));
        font.setBold(false);
        font.setPixelSize(12);
        p.setFont(font);
        p.setPen(colors.windowText().color());
        p.drawText(QRect(118, 37, space, 22), Qt::AlignVCenter, p.fontMetrics().elidedText(m_source, Qt::ElideRight, space));
        p.drawText(rect().adjusted(0, 0, -17, 0), Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("→"));
    }

   private:
    Pack m_pack;
    QString m_source;
    bool m_available;
    QPixmap m_image;
};

QLabel* launcherLogo(int size)
{
    auto* logo = new QLabel;
    auto refresh = [logo, size] { logo->setPixmap(Application::logo().pixmap(size, size)); };
    QObject::connect(APPLICATION->themeManager(), &ThemeManager::appearanceChanged, logo, refresh);
    refresh();
    return logo;
}

QLabel* label(QString text, const char* style)
{
    auto* result = new QLabel(std::move(text));
    result->setStyleSheet(style);
    result->setWordWrap(true);
    result->setTextFormat(Qt::PlainText);
    return result;
}

QPushButton* button(const QString& text, bool primary = false)
{
    auto* result = new QPushButton(text);
    result->setObjectName(primary ? "primary" : "button");
    result->setCursor(Qt::PointingHandCursor);
    return result;
}
}  // namespace

PackHome::PackHome(QWidget* parent) : QWidget(parent)
{
    setObjectName("packHome");
    setAcceptDrops(true);
    setAttribute(Qt::WA_StyledBackground);
    // Stylesheets cache resolved colors. Refresh in place so a system switch keeps
    // the selected pack, focus, scroll position and any pending release check.
    auto applyColors = [this] {
        const auto p = QApplication::palette();
        setStyleSheet(QStringLiteral(R"(
            QWidget#packHome, QWidget#content, QScrollArea { background: %1; color: %2; }
            QLabel { color: %2; }
            QPushButton { color: %3; background: %4; border: 1px solid %5; border-radius: 7px; padding: 7px 12px; }
            QPushButton:hover { background: %6; }
            QPushButton:focus { border: 2px solid %7; }
            QPushButton#primary { background: %8; color: %9; font-weight: bold; }
            QPushButton#primary:hover { border: 2px solid %2; }
            QPushButton:disabled, QPushButton#primary:disabled { background: %4; color: %10; }
        )")
                          .arg(p.base().color().name(), p.text().color().name(), p.buttonText().color().name(), p.button().color().name(),
                               p.mid().color().name(), p.midlight().color().name(), p.link().color().name(), p.highlight().color().name(),
                               p.highlightedText().color().name(), p.color(QPalette::Disabled, QPalette::ButtonText).name()));
    };
    connect(APPLICATION->themeManager(), &ThemeManager::appearanceChanged, this, applyColors);
    applyColors();
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto* nav = new QHBoxLayout;
    nav->setSpacing(8);
    nav->setContentsMargins(22, 12, 22, 12);
    nav->addWidget(launcherLogo(36));
    nav->addWidget(label("Blue Goose", "font-size: 20px; font-weight: bold;"));
    nav->addStretch();
    m_repos = button(tr("Repos"));
    m_repos->setAccessibleName(tr("Repos"));
    m_repos->setToolTip(tr("Follow, refresh or manage pack repositories"));
    nav->addWidget(m_repos);
    connect(m_repos, &QPushButton::clicked, this, &PackHome::manageRepos);
    connect(this, &PackHome::repoStatusChanged, this, [this] {
        m_repos->setText(m_inFlight ? tr("Repos  …") : m_failures.isEmpty() ? tr("Repos") : tr("Repos  !"));
    });
    m_poll.setInterval(60 * 60 * 1000);
    connect(&m_poll, &QTimer::timeout, this, &PackHome::refreshRepos);
    m_redraw.setSingleShot(true);
    m_redraw.setInterval(120);
    connect(&m_redraw, &QTimer::timeout, this, [this] {
        if (m_detail)
            return;
        if (QApplication::activePopupWidget() || QApplication::activeModalWidget()) {
            m_redraw.start(500);
            return;
        }
        reloadView(true);
    });
    auto* classic = button(tr("Library"));
    auto* accounts = button(tr("Accounts"));
    auto* settings = button(tr("Settings"));
    nav->addWidget(classic);
    nav->addWidget(accounts);
    nav->addWidget(settings);
    connect(classic, &QPushButton::clicked, this, &PackHome::classicRequested);
    connect(accounts, &QPushButton::clicked, this, &PackHome::accountsRequested);
    connect(settings, &QPushButton::clicked, this, &PackHome::settingsRequested);
    layout->addLayout(nav);
    m_scroll = new QScrollArea;
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setWidgetResizable(true);
    layout->addWidget(m_scroll);
}

namespace {
QString preferences()
{
    return QDir(APPLICATION->dataRoot()).filePath("bluegoose-home.ini");
}

QList<int> selectPacks(QWidget* parent,
                       const QList<Pack>& entries,
                       const QString& title,
                       bool exporting,
                       const Library& existing = {},
                       const QUrl& source = {},
                       bool* follow = nullptr)
{
    QDialog dialog(parent);
    dialog.setWindowTitle(title);
    dialog.resize(670, 415);
    auto* layout = new QVBoxLayout(&dialog);
    layout->addWidget(label(exporting
                                ? QObject::tr("Choose entries to share. Only pack links and publisher information are included.")
                                : QObject::tr("Select the packs to add. Existing entries with the same ID and source will be refreshed. "
                                              "No mods are installed now. Only trust publishers whose code you would run."),
                            ""));
    QCheckBox* subscribe = nullptr;
    if (follow && isRepoUrl(source)) {
        auto* origin = label(source.toString(), "font-weight: bold;");
        origin->setTextInteractionFlags(Qt::TextSelectableByMouse);
        layout->addWidget(origin);
        subscribe = new QCheckBox(QObject::tr("Follow this repo and automatically list future packs"));
        subscribe->setChecked(*follow);
        layout->addWidget(subscribe);
        auto* tip = label(
            QObject::tr("Following checks this link at startup and hourly. Unchecked new packs start hidden. No automatic installs."), "");
        tip->setVisible(*follow);
        QObject::connect(subscribe, &QCheckBox::toggled, tip, &QWidget::setVisible);
        layout->addWidget(tip);
    }
    auto* list = new QListWidget;
    layout->addWidget(list);
    QHash<QString, int> known;
    for (int i = 0; i < existing.entries.size(); ++i)
        known.insert(existing.entries.at(i).key(), i);
    for (const auto& p : entries) {
        QString text =
            p.title + "   /   " + p.id + "\n" + (p.updateLink().isEmpty() ? QObject::tr("Preview only") : p.updateLink().toString());
        if (!p.portable())
            text = p.title + "\n" + QObject::tr("Local instance — supply its packwiz link to export");
        if (!p.server.isEmpty())
            text += QObject::tr("\nServer — ") + p.server;
        if (!p.background.isEmpty() || !p.logo.isEmpty())
            text += QObject::tr("\nArtwork — ") + p.background.host() + " " + p.logo.host();
        const auto key = p.key();
        const int row = known.value(key, -1);
        if (row >= 0) {
            if (!existing.owner(key).isEmpty())
                text.prepend(QObject::tr("In a followed repo — "));
            else
                text.prepend(existing.entries.at(row).toJson() == p.toJson() ? QObject::tr("Already added — ")
                                                                             : QObject::tr("Update details — "));
        }
        auto* item = new QListWidgetItem(text, list);
        item->setToolTip(text.toHtmlEscaped());
        item->setCheckState((exporting && entries.size() > 1) || existing.hidden.contains(key) ? Qt::Unchecked : Qt::Checked);
    }
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(exporting ? QObject::tr("Export…") : QObject::tr("Add selected"));
    if (subscribe) {
        auto* confirm = buttons->button(QDialogButtonBox::Ok);
        auto change = [confirm](bool on) { confirm->setText(on ? QObject::tr("Follow repo") : QObject::tr("Add selected")); };
        QObject::connect(subscribe, &QCheckBox::toggled, confirm, change);
        change(subscribe->isChecked());
    }
    auto* all = buttons->addButton(QObject::tr("Select all"), QDialogButtonBox::ActionRole);
    QObject::connect(all, &QPushButton::clicked, list, [list] {
        for (int i = 0; i < list->count(); ++i)
            list->item(i)->setCheckState(Qt::Checked);
    });
    layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QList<int> selected;
    const bool accepted = dialog.exec() == QDialog::Accepted;
    if (follow)
        *follow = accepted && subscribe && subscribe->isChecked();
    if (accepted)
        for (int i = 0; i < list->count(); ++i)
            if (list->item(i)->checkState() == Qt::Checked)
                selected.append(i);
    return selected;
}
}  // namespace

bool PackHome::accepts(const QUrl& url)
{
    const auto path = repositoryIndex(url).path().toLower();
    return (url.isLocalFile() || url.scheme() == "https") &&
           (path.endsWith(".json") || path.endsWith(".bluegoose") || (!url.isLocalFile() && path.endsWith("/pack.toml")));
}

void PackHome::dragEnterEvent(QDragEnterEvent* e)
{
    auto urls = e->mimeData()->urls();
    if (!urls.isEmpty() && std::all_of(urls.begin(), urls.end(), [](const QUrl& url) {
            const auto ext = QFileInfo(url.path()).suffix().toLower();
            return accepts(url) || (url.isLocalFile() && (ext == "mrpack" || ext == "zip"));
        }))
        e->acceptProposedAction();
}

void PackHome::dropEvent(QDropEvent* e)
{
    const auto urls = e->mimeData()->urls();
    e->acceptProposedAction();
    emit archivesDropped(urls);
}

void PackHome::importUrl(QUrl url, bool follow)
{
    const auto resolved = repositoryIndex(url);
    if (resolved != url) {
        url = resolved;
        follow = true;
    }
    Collection entry;
    QString error;
    if (url.isLocalFile()) {
        error = entry.load(url.toLocalFile());
    } else if (url.fileName() == "pack.toml" || url.fileName() == "live.json") {
        Pack p;
        error = fromLink(url, {}, p);
        // A raw update link carries no artwork, server or friendly name.
        // Preserve those fields when the same link is dropped again.
        for (const auto& previous : std::as_const(m_library.entries))
            if (previous.key() == p.key()) {
                p = previous;
                break;
            }
        entry.entries.append(p);
    } else {
        QString only;
        if (url.hasFragment()) {
            only = url.fragment().mid(5);
            if (!url.fragment().startsWith("pack=") || !validId(only))
                return void(QMessageBox::warning(this, tr("Collection"), tr("Invalid #pack= ID.")));
            url.setFragment({});
        }
        auto* progress = new QProgressDialog(tr("Reading collection from %1").arg(url.host()), tr("Cancel"), 0, 0, this);
        progress->setMinimumDuration(450);
        progress->setAttribute(Qt::WA_DeleteOnClose);
        progress->setValue(0);
        connect(progress, &QProgressDialog::canceled, progress, &QObject::deleteLater);
        fetch(url, progress, [this, progress, only, url, follow](QByteArray collectionBytes, QString failure) {
            progress->hide();
            progress->deleteLater();
            if (progress->wasCanceled())
                return;
            Collection remote;
            if (failure.isEmpty())
                failure = remote.parse(collectionBytes);
            if (failure.isEmpty() && !only.isEmpty()) {
                remote.entries.removeIf([&](const Pack& p) { return p.id != only; });
                if (remote.entries.size() != 1)
                    failure = tr("Expected exactly one entry with this pack ID.");
            }
            if (!failure.isEmpty())
                QMessageBox::warning(this, tr("Collection"), failure);
            else
                review(remote, only.isEmpty() ? url : QUrl(), follow);
        });
        return;
    }
    if (!error.isEmpty())
        QMessageBox::warning(this, tr("Collection"), error);
    else
        review(entry);
}

void PackHome::addLink()
{
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Add packs"));
    auto* layout = new QFormLayout(&dialog);
    layout->addRow(label(tr("Browse modpacks"), "font-weight: bold;"));
    auto* providers = new QHBoxLayout;
    QString page;
    auto addProvider = [&](const QString& name, const QString& id, const QString& icon) {
        auto* browse = button(name);
        browse->setIcon(QIcon::fromTheme(icon));
        browse->setAutoDefault(false);
        providers->addWidget(browse);
        connect(browse, &QPushButton::clicked, &dialog, [&, id] {
            page = id;
            dialog.accept();
        });
        return browse;
    };
    addProvider("Modrinth", "modrinth", "modrinth");
    auto* curse = addProvider("CurseForge", "flame", "flame");
    if (!(APPLICATION->capabilities() & Application::SupportsFlame)) {
        curse->setEnabled(false);
        curse->setToolTip(tr("CurseForge needs an API key. Check Settings → Services and restart the launcher."));
    }
    addProvider("FTB", "ftb", "ftb_logo");
    addProvider("ATLauncher", "atl", "atlauncher");
    addProvider("Technic", "technic", "technic");
    layout->addRow(providers);
    layout->addRow(label(tr("Import a pack or collection"), "font-weight: bold; padding-top: 8px;"));
    layout->addRow(label(tr("Paste a collection, pack.toml or live.json link. The other fields are optional for a single pack."), ""));
    auto* link = new QLineEdit;
    link->setPlaceholderText("https://packs.example.org/orchard/pack.toml");
    link->setMinimumWidth(380);
    layout->addRow(tr("Link"), link);
    auto* name = new QLineEdit;
    auto* id = new QLineEdit;
    auto* background = new QLineEdit;
    auto* logo = new QLineEdit;
    auto* server = new QLineEdit;
    layout->addRow(tr("Name"), name);
    layout->addRow(tr("Pack ID"), id);
    layout->addRow(tr("Background URL"), background);
    layout->addRow(tr("Logo URL"), logo);
    layout->addRow(tr("Server"), server);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("Review"));
    auto* file = buttons->addButton(tr("Open file…"), QDialogButtonBox::ActionRole);
    bool local = false;
    connect(file, &QPushButton::clicked, &dialog, [&] {
        local = true;
        dialog.accept();
    });
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addRow(buttons);
    link->setFocus();
    while (dialog.exec() == QDialog::Accepted) {
        if (!page.isEmpty()) {
            emit browseRequested(page);
            return;
        }
        if (local) {
            const auto path = QFileDialog::getOpenFileName(this, tr("Open collection"), {}, tr("Blue Goose (*.json *.bluegoose)"));
            if (!path.isEmpty())
                importUrl(QUrl::fromLocalFile(path));
            return;
        }
        QUrl url(link->text().trimmed(), QUrl::StrictMode);
        if (url.scheme() != "https" || !accepts(url)) {
            QMessageBox::warning(this, tr("Check the link"), tr("Use an HTTPS link to a collection, pack.toml or live.json."));
            continue;
        }
        if (url.fileName() != "pack.toml" && url.fileName() != "live.json")
            return importUrl(url);
        if (!id->text().isEmpty())
            url.setFragment("pack=" + id->text().trimmed());
        if (name->text().trimmed().isEmpty() && background->text().trimmed().isEmpty() && logo->text().trimmed().isEmpty() &&
            server->text().trimmed().isEmpty())
            return importUrl(url);
        Pack pack;
        QString error = fromLink(url, name->text().trimmed(), pack);
        if (error.isEmpty()) {
            pack.background = QUrl(background->text().trimmed(), QUrl::StrictMode);
            pack.logo = QUrl(logo->text().trimmed(), QUrl::StrictMode);
            pack.server = server->text().trimmed();
            if ((!background->text().trimmed().isEmpty() && !validUrl(pack.background)) ||
                (!logo->text().trimmed().isEmpty() && !validUrl(pack.logo))) {
                QMessageBox::warning(this, tr("Artwork"), tr("Use a direct HTTPS image link or leave the field blank."));
                continue;
            }
            Collection one;
            one.entries.append(pack);
            Collection checked;
            error = checked.parse(one.encode());
            if (error.isEmpty())
                return review(checked);
        }
        QMessageBox::warning(this, tr("Check the pack details"), error);
    }
}

void PackHome::review(const Collection& incoming, QUrl url, bool follow)
{
    if (!m_error.isEmpty()) {
        QMessageBox::warning(this, tr("Library unavailable"), m_error);
        return;
    }
    const auto selected = selectPacks(this, incoming.entries, incoming.name, false, m_library, url, &follow);
    if (selected.isEmpty() && !follow)
        return;
    auto next = m_library;
    if (follow) {
        if (next.indexOf(url) >= 0) {
            QMessageBox::information(this, tr("Already following"), tr("Use Repos → Refresh all to check this repository."));
            return;
        }
        RepoChanges changes;
        const auto failure = next.apply(url, incoming, changes);
        if (!failure.isEmpty()) {
            QMessageBox::warning(this, tr("Cannot follow repo"), failure);
            return;
        }
    }
    QList<Pack> newGalleries;
    QHash<QString, int> known;
    for (int i = 0; i < m_library.entries.size(); ++i)
        known.insert(m_library.entries.at(i).key(), i);
    for (int i = 0; i < incoming.entries.size(); ++i) {
        const auto& pack = incoming.entries.at(i);
        const auto key = pack.key();
        if (!selected.contains(i)) {
            if (follow && !known.contains(key))
                next.hidden.insert(key);
            continue;
        }
        if (!follow) {
            const int row = known.value(key, -1);
            if (row < 0)
                next.entries.append(pack);
            else if (next.owner(key).isEmpty())
                next.entries[row] = pack;
        }
        next.hidden.remove(key);
        if (!known.contains(key) && !pack.provider.isEmpty())
            newGalleries.append(pack);
    }
    if (!commitLibrary(next))
        return;
    if (follow) {
        m_status[url] = tr("Following · up to date");
        m_failures.remove(url);
        emit repoStatusChanged();
    }
    showLibrary();
    // A batch import should never open an entire stack of artwork dialogs.
    if (selected.size() == 1 && !newGalleries.isEmpty())
        customize(newGalleries.first(), false);
}

void PackHome::exportSelection()
{
    const auto snapshot = m_packs;
    const auto selected = selectPacks(this, snapshot, tr("Export packs"), true);
    if (selected.isEmpty())
        return;
    if (selected.size() > 256) {
        QMessageBox::information(this, tr("Export packs"), tr("Choose up to 256 packs per collection."));
        return;
    }
    Collection output;
    output.name = QInputDialog::getText(this, tr("Export packs"), tr("Collection name"), QLineEdit::Normal, tr("My packs")).trimmed();
    if (output.name.isEmpty())
        return;
    output.id = "list-" + packKey(output.name).left(12);
    for (int index : selected) {
        const Pack& original = snapshot.at(index);
        if (original.portable()) {
            output.entries.append(original);
            continue;
        }
        // A provider project ID alone is not a packwiz update source.
        Pack portable;
        for (;;) {
            bool accepted = false;
            auto link = QInputDialog::getText(
                this, tr("Link a published project"),
                tr("Enter the HTTPS pack.toml or live.json for %1. This exports a reference only.").arg(original.title), QLineEdit::Normal,
                {}, &accepted);
            if (!accepted)
                return;
            QString failure = fromLink(QUrl(link.trimmed(), QUrl::StrictMode), original.title, portable);
            if (failure.isEmpty())
                break;
            QMessageBox::warning(this, tr("Check update link"), failure);
        }
        if (!original.project.isEmpty()) {
            portable.provider = original.provider;
            portable.project = original.project;
        }
        output.entries.append(portable);
    }
    auto file = QFileDialog::getSaveFileName(this, tr("Export packs"), "packs.json", tr("Blue Goose (*.json)"));
    if (file.isEmpty())
        return;
    if (!file.endsWith(".json", Qt::CaseInsensitive))
        file += ".json";
    if (QFileInfo(file) == QFileInfo(libraryPath())) {
        QMessageBox::warning(this, tr("Export packs"), tr("Choose a file outside the active library."));
        return;
    }
    const auto error = output.save(file);
    if (!error.isEmpty())
        QMessageBox::warning(this, tr("Export packs"), error);
}

bool PackHome::commitLibrary(const Library& next)
{
    const auto error = m_error.isEmpty() ? next.saveProfile(libraryPath()) : m_error;
    if (!error.isEmpty()) {
        QMessageBox::warning(this, tr("Cannot save library"), error);
        return false;
    }
    m_library = next;
    return true;
}

void PackHome::showLibrary()
{
    m_library = {};
    m_error = QFile::exists(libraryPath()) ? m_library.loadProfile(libraryPath()) : QString();
    reloadView();
    if (!m_started) {
        m_started = true;
        m_poll.start();
        QTimer::singleShot(0, this, &PackHome::refreshRepos);
    }
}

void PackHome::reloadView(bool keepSelection)
{
    m_redraw.stop();
    const auto current = keepSelection && m_index < m_packs.size() ? m_packs.at(m_index).key() : QString();
    const int scroll = keepSelection ? m_scroll->verticalScrollBar()->value() : 0;
    m_packs.clear();
    m_hidden.clear();
    m_installed.clear();
    m_labels.clear();
    for (const auto& repo : std::as_const(m_library.repos))
        for (const auto& key : repo.keys)
            if (!m_labels.contains(key))
                m_labels.insert(key, repo.name);
    const auto instances = APPLICATION->instances();
    for (int i = 0; i < instances->count(); ++i) {
        auto* instance = instances->at(i);
        if (instance->getManagedPackType() == "bluegoose")
            m_installed.insert(instance->getManagedPackID());
    }
    m_star = QSettings(preferences(), QSettings::IniFormat).value("star").toString();
    const auto packs = homePacks(m_library);
    for (const auto& pack : packs) {
        const auto key = pack.key();
        if (m_library.hidden.contains(key))
            m_hidden.append(pack);
        else if (key == m_star)
            m_packs.prepend(pack);
        else
            m_packs.append(pack);
    }
    m_index = 0;
    if (!current.isEmpty())
        for (int i = 0; i < m_packs.size(); ++i)
            if (m_packs.at(i).key() == current) {
                m_index = i;
                break;
            }
    render(false);
    if (scroll)
        m_scroll->verticalScrollBar()->setValue(scroll);
}

void PackHome::star(const Pack& pack)
{
    QSettings(preferences(), QSettings::IniFormat).setValue("star", m_star == pack.key() ? QString() : pack.key());
    showLibrary();
}

void PackHome::customize(const Pack& pack, bool detail)
{
    if (editArtwork(pack, this))
        render(detail);
}

void PackHome::showMenu(Pack pack, QPoint position, bool detail)
{
    QMenu menu(this);
    auto* favorite = menu.addAction(pack.key() == m_star ? tr("Unstar") : tr("Star this pack"));
    auto* artwork = menu.addAction(tr("Edit artwork…"));
    auto* hide = menu.addAction(tr("Hide pack"));
    QAction* copy = nullptr;
    if (!pack.updateLink().isEmpty())
        copy = menu.addAction(tr("Copy update link"));
    QAction* remove = nullptr;
    QAction* uninstallAction = nullptr;
    if (pack.portable()) {
        if (installed(pack) && !pack.updateLink().isEmpty())
            uninstallAction = menu.addAction(tr("Uninstall…"));
        else if (!installed(pack) && m_library.owner(pack.key()).isEmpty())
            remove = menu.addAction(tr("Remove from library"));
    }
    auto* selected = menu.exec(position);
    if (!selected)
        return;
    if (selected == favorite) {
        star(pack);
        return;
    }
    if (selected == artwork)
        customize(pack, detail);
    if (selected == hide)
        return hidePack(pack);
    if (selected == uninstallAction)
        return uninstall(pack);
    if (selected == remove && !installed(pack) && m_library.owner(pack.key()).isEmpty()) {
        auto next = m_library;
        next.entries.removeIf([&](const Pack& p) { return pack.key() == p.key(); });
        if (!commitLibrary(next))
            return;
        if (m_star == pack.key())
            QSettings(preferences(), QSettings::IniFormat).remove("star");
        return reloadView();
    }
    if (selected == copy)
        QApplication::clipboard()->setText(pack.updateLink().toString(QUrl::FullyEncoded));
}

QString PackHome::sourceLabel(const Pack& pack) const
{
    auto source = m_labels.value(pack.key());
    if (source.isEmpty())
        return pack.genre();
    return source + "  ·  " + pack.genre();
}

void PackHome::render(bool detail)
{
    m_detail = detail;
    // Cancel old page callbacks before rebuilding, even if a nested dialog processes events.
    if (auto* old = m_scroll->takeWidget()) {
        old->setObjectName("retired");
        old->hide();
        old->deleteLater();
    }
    auto* body = new QWidget;
    body->setObjectName("content");
    auto* layout = new QVBoxLayout(body);
    layout->setContentsMargins(22, 5, 22, 20);
    layout->setSpacing(9);
    if (!m_error.isEmpty())
        layout->addWidget(label(tr("Could not open bluegoose-library.json. %1").arg(m_error), ""));

    auto* header = new QHBoxLayout;
    layout->addLayout(header);
    if (detail) {
        auto* back = button(tr("←  All packs"));
        connect(back, &QPushButton::clicked, this, &PackHome::showLibrary);
        header->addWidget(back);
        header->addStretch();
    } else if (!m_packs.isEmpty()) {
        header->addWidget(label(tr("My packs"), "font-size: 20px; font-weight: bold;"));
        header->addStretch();
        auto* add = button(tr("Add packs"), true);
        auto* share = button(tr("Export packs…"));

        share->setToolTip(tr("Share one or more Blue Goose entries with their update links."));
        header->addWidget(add);
        header->addWidget(share);
        connect(add, &QPushButton::clicked, this, &PackHome::addLink);
        connect(share, &QPushButton::clicked, this, &PackHome::exportSelection);
    }
    if (!detail && !m_hidden.isEmpty()) {
        if (m_packs.isEmpty())
            header->addStretch();
        auto* hidden = button(tr("Hidden packs (%1)").arg(m_hidden.size()));
        header->addWidget(hidden);
        connect(hidden, &QPushButton::clicked, this, &PackHome::hiddenPacks);
    }
    if (m_packs.isEmpty()) {
        auto* panel = new Landscape(Pack{});
        auto* content = new QVBoxLayout(panel);
        content->setContentsMargins(36, 36, 36, 36);
        content->addStretch();
        content->addWidget(launcherLogo(80));
        content->addWidget(label(m_hidden.isEmpty() ? tr("Bring your packs to Blue Goose") : tr("All your packs are hidden"),
                                 "color: white; font-size: 28px; font-weight: bold;"));
        content->addWidget(label(m_hidden.isEmpty() ? tr("Browse modpacks, drop a collection, or follow a repo.")
                                                    : tr("Open Hidden packs to bring them back, or add a new pack."),
                                 "color: #cdedff; font-size: 15px;"));
        content->addSpacing(12);
        auto* add = button(tr("Add packs"), true);
        auto* options = new QHBoxLayout;
        options->addWidget(add);
        auto* repo = button(tr("Follow repo…"));
        options->addWidget(repo);
        options->addStretch();
        content->addLayout(options);
        connect(repo, &QPushButton::clicked, this, &PackHome::manageRepos);
        connect(add, &QPushButton::clicked, this, &PackHome::addLink);
        content->addSpacing(22);
        layout->addWidget(panel, 1);
        m_scroll->setWidget(body);
        return;
    }

    const auto pack = m_packs.at(m_index);
    auto* hero = new Landscape(pack);
    hero->setMinimumHeight(300);
    auto* overlay = new QVBoxLayout(hero);
    overlay->setContentsMargins(22, 16, 22, 16);
    auto* top = new QHBoxLayout;
    auto* genre = label(pack.genre(), "color: #cff5ff; font-size: 13px; font-weight: bold;");
    top->addWidget(genre, 1);
    if (detail) {
        auto* hide = button(tr("Hide pack"));
        top->addWidget(hide);
        connect(hide, &QPushButton::clicked, body, [this, pack] { hidePack(pack); });
    }
    auto* art = button(tr("Artwork…"));
    top->addWidget(art);
    auto* favorite = button({});
    favorite->setCheckable(true);
    top->addWidget(favorite);
    overlay->addLayout(top);
    overlay->addStretch();
    auto* logo = new Logo(pack);
    overlay->addWidget(logo);
    auto updateHero = [this, hero, genre, logo, favorite, body] {
        if (body->objectName() == "retired" || m_index >= m_packs.size())
            return;
        const auto& current = m_packs.at(m_index);
        hero->setPack(current);
        logo->setPack(current);
        genre->setText(sourceLabel(current));
        const bool pinned = m_star == current.key();
        favorite->setText(pinned ? tr("★ Starred") : tr("☆ Star"));
        favorite->setChecked(pinned);
        favorite->setAccessibleName(pinned ? tr("Unstar pack") : tr("Star pack"));
    };
    updateHero();
    connect(favorite, &QPushButton::clicked, body, [this] { star(m_packs.at(m_index)); });
    connect(art, &QPushButton::clicked, body, [this, detail] { customize(m_packs.at(m_index), detail); });
    hero->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(hero, &QWidget::customContextMenuRequested, body,
            [this, hero, detail](QPoint pos) { showMenu(m_packs.at(m_index), hero->mapToGlobal(pos), detail); });
    QList<PackRow*> rows;
    if (!detail) {
        for (int i = 0; i < m_packs.size(); ++i) {
            const auto& entry = m_packs.at(i);
            auto* row = new PackRow(entry, sourceLabel(entry),
                                    entry.portable() && !entry.updateLink().isEmpty() && !m_installed.contains(entry.key()));

            row->setContextMenuPolicy(Qt::CustomContextMenu);
            connect(row, &QWidget::customContextMenuRequested, body,
                    [this, row, entry](QPoint pos) { showMenu(entry, row->mapToGlobal(pos), false); });
            connect(row, &QAbstractButton::clicked, body, [this, i] {
                m_index = i;
                render(true);
            });
            rows.append(row);
        }
    }
    auto requestArt = artworkLoader(m_packs, body, [this, rows, updateHero](int i) {
        if (!rows.isEmpty())
            rows.at(i)->refresh();
        if (i == m_index)
            updateHero();
    });
    requestArt(m_index, true);
    for (int i = 0; i < rows.size(); ++i)
        rows.at(i)->firstPaint = [requestArt, i] { requestArt(i, false); };
    if (!detail) {
        auto* controls = new QHBoxLayout;
        auto* open = button(tr("View pack  →"), true);
        controls->addWidget(open);
        controls->addStretch();
        connect(open, &QPushButton::clicked, body, [this] { render(true); });
        if (m_packs.size() > 1)
            for (int direction : { -1, 1 }) {
                auto* arrow = button(direction < 0 ? "←" : "→");
                arrow->setAccessibleName(direction < 0 ? tr("Previous featured pack") : tr("Next featured pack"));
                controls->addWidget(arrow);
                connect(arrow, &QPushButton::clicked, body, [this, direction, updateHero, requestArt] {
                    int count = m_packs.size();
                    m_index = (m_index + direction + count) % count;
                    updateHero();
                    requestArt(m_index, true);
                });
            }
        overlay->addLayout(controls);
    }
    layout->addWidget(hero);
    if (detail) {
        layout->addWidget(label(pack.title, "font-size: 20px; font-weight: bold;"));
        if (!pack.description.isEmpty())
            layout->addWidget(label(pack.description, "font-size: 15px;"));
        auto* status = label({}, "font-size: 14px;");
        layout->addWidget(status);
        auto* actions = new QHBoxLayout;
        bool managed = pack.portable() || !pack.legacy.isEmpty();
        const bool missing = pack.portable() && !pack.updateLink().isEmpty() && !installed(pack);
        auto* play = button(missing ? tr("Install and play") : managed ? tr("Update and play") : tr("Play"), true);
        auto* join = button(tr("Join"));
        auto* mods = button(tr("Manage mods"));
        auto* refresh = button(tr("Check again"));
        actions->addWidget(play);
        if (!pack.server.isEmpty()) {
            actions->addWidget(join);
            layout->addWidget(label(tr("Server — %1").arg(pack.server), ""));
        } else
            join->deleteLater();
        actions->addWidget(mods);
        actions->addStretch();
        auto* uninstallButton = button(tr("Uninstall…"));
        actions->addWidget(uninstallButton);
        uninstallButton->setVisible(pack.portable() && !pack.updateLink().isEmpty() && !missing);
        connect(uninstallButton, &QPushButton::clicked, body, [this, pack] { uninstall(pack); });
        actions->addWidget(refresh);
        layout->addLayout(actions);
        mods->setEnabled(installed(pack));
        connect(mods, &QPushButton::clicked, body, [pack] {
            if (auto* inst = installed(pack))
                APPLICATION->showInstanceWindow(inst, "mods");
        });
        auto release = std::make_shared<Release>();
        auto launch = [this, pack, release, status, mods, managed, play, uninstallButton](bool connectToServer) {
            QString error;
            if (!installed(pack) && managed &&
                QMessageBox::question(this, tr("Trust pack publisher?"),
                                      tr("Install and follow updates from %1? Mods run code on this computer. Packwiz can change or remove "
                                         "managed files. Only continue if you trust this publisher.")
                                          .arg(pack.updateLink().host()),
                                      QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
                return;
            auto* inst = managed ? ensureInstance(pack, *release, error) : installed(pack);
            if (!inst) {
                status->setText(error.isEmpty() ? tr("Instance unavailable.") : error);
                return;
            }
            mods->setEnabled(true);
            if (pack.portable()) {
                uninstallButton->show();
                play->setText(tr("Update and play"));
            }
            MinecraftTarget::Ptr target;
            if (connectToServer)
                target = std::make_shared<MinecraftTarget>(MinecraftTarget::parse(pack.server, false));
            if (!APPLICATION->launch(inst, LaunchMode::Normal, target))
                status->setText(tr("Unable to launch. Check the Library for details."));
        };
        connect(play, &QPushButton::clicked, body, [launch] { launch(false); });
        if (!pack.server.isEmpty())
            connect(join, &QPushButton::clicked, body, [launch] { launch(true); });
        if (managed && (!pack.updateLink().isEmpty() || !pack.legacy.isEmpty())) {
            auto check = [=] {
                play->setEnabled(false);
                if (!pack.server.isEmpty())
                    join->setEnabled(false);
                refresh->setEnabled(false);
                status->setText(tr("Checking release…"));
                fetchRelease(pack.key(), body, [=](Release value, QString error) {
                    refresh->setEnabled(true);
                    if (!error.isEmpty()) {
                        status->setText(error);
                        return;
                    }
                    *release = value;
                    status->setText(QObject::tr("Available release — %1  %2").arg(value.version, value.revision));
                    play->setEnabled(true);
                    if (!pack.server.isEmpty())
                        join->setEnabled(true);
                });
            };
            connect(refresh, &QPushButton::clicked, body, check);
            check();
        } else {
            refresh->hide();
            if (managed) {
                play->setEnabled(false);
                if (!pack.server.isEmpty())
                    join->setEnabled(false);
                status->setText(tr("Preview only. No update source has been published."));
            }
        }
    } else {
        layout->addSpacing(4);
        for (auto* row : std::as_const(rows))
            layout->addWidget(row);
    }
    layout->addStretch();
    m_scroll->setWidget(body);
    m_scroll->verticalScrollBar()->setValue(0);
}

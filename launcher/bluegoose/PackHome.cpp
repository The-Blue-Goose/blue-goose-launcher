// SPDX-License-Identifier: GPL-3.0-only
#include "PackHome.h"
#include "OfficialPack.h"
#include "Application.h"
#include "ui/themes/ThemeManager.h"
#include "minecraft/MinecraftInstance.h"

#include <QAbstractButton>
#include <QContextMenuEvent>
#include <QFileInfo>
#include <functional>
#include <QBoxLayout>
#include <QFrame>
#include <QDir>
#include <QFileDialog>
#include <QImageReader>
#include <QMenu>
#include <QSaveFile>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QPixmapCache>
#include <QScrollArea>
#include <QScrollBar>

using namespace BlueGoose;

namespace {
void cover(QPainter& p, QRect box, const QPixmap& image)
{
    if (image.isNull() || box.isEmpty()) return;
    auto size = image.size().scaled(box.size(), Qt::KeepAspectRatioByExpanding);
    QRectF source((size.width() - box.width()) / 2., (size.height() - box.height()) / 2., box.width(), box.height());
    const qreal scale = qreal(image.width()) / size.width();
    p.drawPixmap(box, image, QRectF(source.topLeft() * scale, source.size() * scale));
}

QString logoPath(const Pack& pack)
{
    return QDir(APPLICATION->dataRoot()).filePath("pack-logos/" + pack.id + ".png");
}

QImage readLogo(const QString& path)
{
    QImageReader reader(path);
    reader.setAutoTransform(true);
    // The logo occupies at most 440 x 155 logical pixels. Keep enough for 3x displays.
    const QSize bounds(1320, 465);
    const auto size = reader.size();
    if (size.isEmpty()) return {};
    if (size.width() > bounds.width() || size.height() > bounds.height())
        reader.setScaledSize(size.scaled(bounds, Qt::KeepAspectRatio).expandedTo(QSize(1, 1)));
    return reader.read();
}

QPixmap packLogo(const Pack& pack)
{
    // Read custom files directly so a same-second replacement cannot hit Qt's file cache.
    const auto file = logoPath(pack);
    if (QFile::exists(file)) {
        const auto custom = readLogo(file);
        if (!custom.isNull()) return QPixmap::fromImage(custom);
    }
    QPixmap logo;
    const auto resource = ":/bluegoose/logos/" + pack.id + ".png";
    if (!QPixmapCache::find(resource, &logo)) {
        logo = QPixmap::fromImage(readLogo(resource));
        QPixmapCache::insert(resource, logo);
    }
    return logo;
}

void logoMenu(QWidget* parent, const Pack& pack, const QPoint& position, const std::function<void()>& refresh)
{
    QMenu menu(parent);
    auto* change = menu.addAction(QObject::tr("Change pack logo…"));
    auto* reset = menu.addAction(QObject::tr("Restore default logo"));
    reset->setEnabled(QFile::exists(logoPath(pack)));
    auto* selected = menu.exec(position);
    if (selected == reset) {
        if (!QFile::remove(logoPath(pack)))
            QMessageBox::warning(parent, QObject::tr("Pack logo"), QObject::tr("Could not restore the default logo."));
        else refresh();
    } else if (selected == change) {
        const auto file = QFileDialog::getOpenFileName(parent, QObject::tr("Choose a pack logo"), {},
                                                       QObject::tr("Images (*.png *.jpg *.jpeg *.webp *.bmp)"));
        if (file.isEmpty()) return;
        const auto image = readLogo(file);
        if (image.isNull()) {
            QMessageBox::warning(parent, QObject::tr("Pack logo"), QObject::tr("Could not read that image."));
            return;
        }
        const auto path = logoPath(pack);
        QSaveFile output(path);
        if (!QDir().mkpath(QFileInfo(path).absolutePath()) || !output.open(QIODevice::WriteOnly) ||
            !image.save(&output, "PNG") || !output.commit()) {
            QMessageBox::warning(parent, QObject::tr("Pack logo"), QObject::tr("Could not save the logo."));
            return;
        }
        refresh();
    }
}

class Logo final : public QWidget {
public:
    explicit Logo(const Pack& pack) {
        setMinimumHeight(125);
        setMaximumHeight(155);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        setToolTip(QObject::tr("Right-click to change the pack logo"));
        setPack(pack);
    }
    void setPack(const Pack& pack) {
        m_pack = pack;
        m_image = packLogo(pack);
        setAccessibleName(pack.title + QObject::tr(" logo"));
        update();
    }
protected:
    void paintEvent(QPaintEvent*) override {
        if (m_image.isNull()) return;
        QPainter painter(this);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        const auto target = m_image.size().scaled(size().boundedTo(QSize(440, height())), Qt::KeepAspectRatio);
        painter.drawPixmap(QRect(QPoint(0, (height() - target.height()) / 2), target), m_image);
    }
    void contextMenuEvent(QContextMenuEvent* event) override {
        logoMenu(this, m_pack, event->globalPos(), [this] { m_image = packLogo(m_pack); update(); });
    }
private:
    Pack m_pack;
    QPixmap m_image;
};

class Landscape final : public QWidget {
public:
    explicit Landscape(const Pack& pack) : m_image(pack.image()) {}
    void setPack(const Pack& pack) {
        m_image.load(pack.image());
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
    explicit PackRow(const Pack& pack) : m_pack(pack) {
        const auto key = pack.image() + "#thumb";
        if (!QPixmapCache::find(key, &m_image)) {
            QImageReader reader(pack.image());
            const auto originalSize = reader.size();
            if (originalSize.isValid()) reader.setScaledSize(originalSize.scaled(184, 112, Qt::KeepAspectRatioByExpanding));
            m_image = QPixmap::fromImageReader(&reader);
            QPixmapCache::insert(key, m_image);
        }
        setText(pack.title);
        setAccessibleDescription(pack.genre);
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
        setMinimumHeight(72);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }
protected:
    void paintEvent(QPaintEvent*) override {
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
        cover(p, thumb, m_image);
        p.restore();
        auto font = p.font();
        font.setPixelSize(16);
        font.setBold(true);
        p.setFont(font);
        p.setPen(colors.text().color());
        p.drawText(QRect(118, 10, width()-151, 26), Qt::AlignVCenter, m_pack.title);
        font.setBold(false);
        font.setPixelSize(12);
        p.setFont(font);
        p.setPen(colors.windowText().color());
        p.drawText(QRect(118, 37, width()-151, 22), Qt::AlignVCenter, m_pack.genre);
        p.drawText(rect().adjusted(0,0,-17,0), Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("→"));
    }
private:
    Pack m_pack;
    QPixmap m_image;
};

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
}

PackHome::PackHome(QWidget* parent) : QWidget(parent)
{
    setObjectName("packHome");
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
        )").arg(p.base().color().name(), p.text().color().name(), p.buttonText().color().name(),
                p.button().color().name(), p.mid().color().name(), p.midlight().color().name(),
                p.link().color().name(), p.highlight().color().name(), p.highlightedText().color().name(),
                p.color(QPalette::Disabled, QPalette::ButtonText).name()));
    };
    connect(APPLICATION->themeManager(), &ThemeManager::appearanceChanged, this, applyColors);
    applyColors();
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto* nav = new QHBoxLayout;
    nav->setSpacing(8);
    nav->setContentsMargins(22, 12, 22, 12);
    auto* logo = new QLabel;
    logo->setPixmap(QIcon(":/io.github.TheBlueGoose.BlueGooseLauncher.svg").pixmap(36, 36));
    nav->addWidget(logo);
    nav->addWidget(label("Blue Goose", "font-size: 20px; font-weight: bold;"));
    nav->addStretch();
    auto* classic = button(tr("Prism library"));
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

void PackHome::showLibrary() { render(false); }

void PackHome::render(bool detail)
{
    // Delete the previous page to disconnect any outstanding release lookup.
    if (auto* old = m_scroll->takeWidget()) { old->hide(); old->deleteLater(); }
    auto* body = new QWidget;
    body->setObjectName("content");
    auto* layout = new QVBoxLayout(body);
    layout->setContentsMargins(22, 5, 22, 20);
    layout->setSpacing(9);
    const auto& pack = packs().at(m_index);
    if (detail) {
        auto* back = button(tr("←  All packs"));
        layout->addWidget(back, 0, Qt::AlignLeft);
        connect(back, &QPushButton::clicked, this, &PackHome::showLibrary);
    }
    auto* hero = new Landscape(pack);
    hero->setMinimumHeight(detail ? 300 : 310);
    auto* overlay = new QVBoxLayout(hero);
    overlay->setContentsMargins(24, 18, 24, 18);
    overlay->addStretch();
    auto* genre = label(pack.genre.toUpper(), "color: #cff5ff; font-size: 12px; font-weight: bold;");
    overlay->addWidget(genre);
    auto* packLogoWidget = new Logo(pack);
    overlay->addWidget(packLogoWidget);
    hero->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(hero, &QWidget::customContextMenuRequested, hero, [this, hero, packLogoWidget](const QPoint& pos) {
        const auto& featured = packs().at(m_index);
        logoMenu(hero, featured, hero->mapToGlobal(pos), [&] { packLogoWidget->setPack(featured); });
    });
    if (!detail) {
        auto* controls = new QHBoxLayout;
        auto* open = button(tr("View pack  →"), true);
        connect(open, &QPushButton::clicked, this, [this] { render(true); });
        controls->addWidget(open);
        controls->addStretch();
        for (int direction : { -1, 1 }) {
            auto* arrow = button(direction < 0 ? "←" : "→");
            arrow->setAccessibleName(direction < 0 ? tr("Previous featured pack") : tr("Next featured pack"));
            controls->addWidget(arrow);
            connect(arrow, &QPushButton::clicked, hero, [this, direction, hero, genre, packLogoWidget] {
                int count = static_cast<int>(packs().size());
                m_index = (m_index + direction + count) % count;
                const auto& featured = packs().at(m_index);
                hero->setPack(featured);
                genre->setText(featured.genre.toUpper());
                packLogoWidget->setPack(featured);
            });
        }
        overlay->addLayout(controls);
    }
    layout->addWidget(hero);
    if (detail) {
        layout->addSpacing(4);
        layout->addWidget(label(pack.description, "font-size: 17px;"));
        auto* status = label({}, "font-size: 14px;");
        layout->addWidget(status);
        auto* actions = new QHBoxLayout;
        auto* play = button(tr("Update and play"), true);
        auto* mods = button(tr("Manage mods"));
        auto* refresh = button(tr("Check again"));
        actions->addWidget(play);
        actions->addWidget(mods);
        actions->addWidget(refresh);
        actions->addStretch();
        layout->addLayout(actions);
        play->setEnabled(false);
        mods->setEnabled(installed(pack));
        connect(mods, &QPushButton::clicked, body, [pack] {
            if (auto* instance = installed(pack)) APPLICATION->showInstanceWindow(instance, "mods");
        });
        auto selected = std::make_shared<Release>();
        connect(play, &QPushButton::clicked, body, [this, pack, selected, mods, status] {
            QString failure;
            if (auto* instance = ensureInstance(pack, *selected, failure)) {
                mods->setEnabled(true);
                if (!APPLICATION->launch(instance))
                    status->setText(tr("Unable to start this instance. Check the Prism library for details."));
            } else {
                QMessageBox::warning(this, tr("Install pack"), failure);
            }
        });
        auto check = [pack, play, refresh, status, body, selected] {
            refresh->setEnabled(false);
            play->setEnabled(false);
            status->setText(tr("Checking server release…"));
            fetchRelease(pack.id, body, [play, refresh, status, selected](Release release, QString error) {
                refresh->setEnabled(true);
                if (!error.isEmpty()) { status->setText(error); return; }
                const auto revision = release.version.isEmpty() ? release.manifest.path().section('/', 3, 3).left(8) : release.version;
                status->setText(tr("Server release  ·  %1").arg(revision));
                *selected = std::move(release);
                play->setEnabled(true);
            });
        };
        connect(refresh, &QPushButton::clicked, body, check);
        check();
    } else {
        layout->addSpacing(5);
        layout->addWidget(label(tr("Official packs"), "font-size: 20px; font-weight: bold;"));
        for (int i = 0; i < static_cast<int>(packs().size()); ++i) {
            auto* row = new PackRow(packs()[i]);
            layout->addWidget(row);
            row->setContextMenuPolicy(Qt::CustomContextMenu);
            connect(row, &QWidget::customContextMenuRequested, row, [this, row, i, packLogoWidget](const QPoint& pos) {
                logoMenu(row, packs().at(i), row->mapToGlobal(pos), [this, i, packLogoWidget] {
                    if (m_index == i) packLogoWidget->setPack(packs().at(i));
                });
            });
            connect(row, &QAbstractButton::clicked, this, [this, i] { m_index = i; render(true); });
        }
    }
    layout->addStretch();
    m_scroll->setWidget(body);
    m_scroll->verticalScrollBar()->setValue(0);
}

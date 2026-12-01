// SPDX-License-Identifier: GPL-3.0-only
#include "PackHome.h"
#include "OfficialPack.h"
#include "Application.h"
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
#include <QScrollArea>
#include <QScrollBar>

using namespace BlueGoose;

namespace {
void cover(QPainter& p, QRect box, const QPixmap& image)
{
    if (image.isNull()) return;
    auto size = image.size().scaled(box.size(), Qt::KeepAspectRatioByExpanding);
    QRectF source((size.width() - box.width()) / 2., (size.height() - box.height()) / 2., box.width(), box.height());
    const qreal scale = qreal(image.width()) / size.width();
    p.drawPixmap(box, image, QRectF(source.topLeft() * scale, source.size() * scale));
}

QString logoPath(const Pack& pack)
{
    return QDir(APPLICATION->dataRoot()).filePath("pack-logos/" + pack.id + ".png");
}

QPixmap packLogo(const Pack& pack)
{
    QPixmap logo(logoPath(pack));
    if (logo.isNull()) logo.load(":/bluegoose/logos/" + pack.id + ".png");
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
        QImageReader reader(file);
        reader.setAutoTransform(true);
        const auto image = reader.read();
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
    explicit Logo(const Pack& pack) : m_pack(pack), m_image(packLogo(pack)) {
        setMinimumHeight(125);
        setMaximumHeight(155);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        setAccessibleName(pack.title + QObject::tr(" logo"));
        setToolTip(QObject::tr("Right-click to change the pack logo"));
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
        QImageReader reader(pack.image());
        const auto originalSize = reader.size();
        if (originalSize.isValid()) reader.setScaledSize(originalSize.scaled(184, 110, Qt::KeepAspectRatioByExpanding));
        m_image = QPixmap::fromImageReader(&reader);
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
        p.setBrush(QColor(underMouse() || hasFocus() ? "#204862" : "#122f44"));
        p.setPen(QColor(hasFocus() ? "#97def2" : "#26475b"));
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
        p.setPen(QColor("#f2faff"));
        p.drawText(QRect(118, 10, width()-151, 26), Qt::AlignVCenter, m_pack.title);
        font.setBold(false);
        font.setPixelSize(12);
        p.setFont(font);
        p.setPen(QColor("#abcbdc"));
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
    setStyleSheet(R"(
        QWidget#packHome, QWidget#content, QScrollArea { background: #0b2233; color: #eff8ff; }
        QPushButton { color: #e6f5fd; background: #193d54; border: 1px solid #375b70; border-radius: 7px; padding: 7px 12px; }
        QPushButton:hover { background: #29526a; }
        QPushButton:focus { border: 2px solid #8fdaee; }
        QPushButton#primary { background: #b8eaf0; color: #0b3042; font-weight: bold; }
        QPushButton#primary:hover { background: #dcf9fb; }
        QPushButton:disabled { background: #223947; color: #a0b4bf; }
    )");
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto* nav = new QHBoxLayout;
    nav->setSpacing(8);
    nav->setContentsMargins(22, 12, 22, 12);
    auto* logo = new QLabel;
    logo->setPixmap(QIcon(":/io.github.TheBlueGoose.BlueGooseLauncher.svg").pixmap(36, 36));
    nav->addWidget(logo);
    nav->addWidget(label("Blue Goose", "color: #e6f6ff; font-size: 20px; font-weight: bold;"));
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
    showLibrary();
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
    overlay->addWidget(label(pack.genre.toUpper(), "color: #cff5ff; font-size: 12px; font-weight: bold;"));
    auto* packLogoWidget = new Logo(pack);
    overlay->addWidget(packLogoWidget);
    hero->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(hero, &QWidget::customContextMenuRequested, hero, [this, hero, pack, detail](const QPoint& pos) {
        logoMenu(hero, pack, hero->mapToGlobal(pos), [this, detail] { render(detail); });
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
            connect(arrow, &QPushButton::clicked, this, [this, direction] {
                int count = static_cast<int>(packs().size());
                m_index = (m_index + direction + count) % count;
                render(false);
            });
        }
        overlay->addLayout(controls);
    }
    layout->addWidget(hero);
    if (detail) {
        layout->addSpacing(4);
        layout->addWidget(label(pack.description, "color: #e8f7ff; font-size: 17px;"));
        auto* status = label(tr("Checking server release…"), "color: #afd0e0; font-size: 14px;");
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
        connect(refresh, &QPushButton::clicked, this, [this] { render(true); });
        fetchRelease(pack.id, body, [this, pack, play, mods, status, body](Release release, QString error) {
            if (!error.isEmpty()) { status->setText(error); return; }
            status->setText(tr("Server release  ·  %1").arg(release.version.isEmpty() ? release.manifest.path().section('/', 3, 3).left(8) : release.version));
            play->setEnabled(true);
            connect(play, &QPushButton::clicked, body, [this, pack, release, mods] {
                QString failure;
                if (auto* instance = ensureInstance(pack, release, failure)) {
                    mods->setEnabled(true);
                    if (!instance->isRunning()) APPLICATION->launch(instance);
                } else {
                    QMessageBox::warning(this, tr("Install pack"), failure);
                }
            });
        });
    } else {
        layout->addSpacing(5);
        layout->addWidget(label(tr("Official packs"), "color: #e6f6ff; font-size: 20px; font-weight: bold;"));
        for (int i = 0; i < static_cast<int>(packs().size()); ++i) {
            auto* row = new PackRow(packs()[i]);
            layout->addWidget(row);
            row->setContextMenuPolicy(Qt::CustomContextMenu);
            connect(row, &QWidget::customContextMenuRequested, row, [this, row, i](const QPoint& pos) {
                logoMenu(row, packs().at(i), row->mapToGlobal(pos), [this] { render(false); });
            });
            connect(row, &QAbstractButton::clicked, this, [this, i] { m_index = i; render(true); });
        }
    }
    layout->addStretch();
    m_scroll->setWidget(body);
    m_scroll->verticalScrollBar()->setValue(0);
}

// SPDX-License-Identifier: GPL-3.0-only
#include "Application.h"
#include "Fetch.h"
#include "InstanceDirUpdate.h"
#include "InstanceList.h"
#include "OfficialPack.h"
#include "PackHome.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"

#include <QClipboard>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

using namespace BlueGoose;

void PackHome::refreshRepos()
{
    if (!m_error.isEmpty() || m_inFlight || m_library.repos.isEmpty())
        return;
    for (const auto& repo : std::as_const(m_library.repos)) {
        m_pending.append(repo.url);
        m_status[repo.url] = tr("Waiting…");
    }
    // Two workers keep a slow host from blocking the rest of the library.
    fetchNextRepo();
    fetchNextRepo();
    emit repoStatusChanged();
}

void PackHome::fetchNextRepo()
{
    if (m_pending.isEmpty())
        return;
    const auto url = m_pending.takeFirst();
    ++m_inFlight;
    const auto generation = m_generation.value(url);
    m_status[url] = tr("Checking…");
    fetch(url, this, [this, url, generation](QByteArray bytes, QString error) {
        --m_inFlight;
        // Work from the current library. The user may have imported, hidden or
        // installed other entries while this request was in flight.
        if (generation == m_generation.value(url) && m_error.isEmpty() && m_library.indexOf(url) >= 0) {
            Collection catalog;
            RepoChanges changes;
            if (error.isEmpty())
                error = catalog.parse(bytes);
            if (error.isEmpty()) {
                auto next = m_library;
                error = next.apply(url, catalog, changes);
                if (error.isEmpty() && changes.changed) {
                    error = next.saveProfile(libraryPath());
                    if (error.isEmpty()) {
                        m_library = std::move(next);
                        m_redraw.start(120);
                    }
                }
            }
            if (!error.isEmpty()) {
                m_failures.insert(url);
                m_status[url] = tr("Saved list kept · %1").arg(error);
            } else {
                m_failures.remove(url);
                auto summary =
                    changes.changed
                        ? tr("%1 new · %2 updated · %3 kept locally").arg(changes.added).arg(changes.updated).arg(changes.retained)
                        : tr("Up to date");
                m_status[url] = tr("%1 · %2").arg(QTime::currentTime().toString("HH:mm"), summary);
            }
        }
        fetchNextRepo();
        emit repoStatusChanged();
    });
}

void PackHome::manageRepos()
{
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Pack repositories"));
    dialog.resize(655, 400);
    auto* layout = new QVBoxLayout(&dialog);
    auto* explanation =
        new QLabel(tr("Follow a hosted collection to see new packs automatically. Blue Goose checks on startup and every hour. You choose "
                      "what to install."));
    explanation->setWordWrap(true);
    layout->addWidget(explanation);
    auto* addRow = new QHBoxLayout;
    auto* link = new QLineEdit;
    link->setPlaceholderText(tr("Collection URL or https://github.com/owner/repo"));
    link->setAccessibleName(tr("Repository link"));
    auto* follow = new QPushButton(tr("Follow repo…"));
    follow->setDefault(true);
    addRow->addWidget(link, 1);
    addRow->addWidget(follow);
    layout->addLayout(addRow);
    auto* list = new QListWidget;
    list->setWordWrap(true);
    list->setTextElideMode(Qt::ElideMiddle);
    list->setSpacing(4);
    layout->addWidget(list, 1);
    auto* controls = new QDialogButtonBox(QDialogButtonBox::Close);
    auto* refresh = controls->addButton(tr("Refresh all"), QDialogButtonBox::ActionRole);
    auto* copy = controls->addButton(tr("Copy link"), QDialogButtonBox::ActionRole);
    auto* remove = controls->addButton(tr("Unfollow…"), QDialogButtonBox::ActionRole);
    layout->addWidget(controls);
    auto selection = [list] { return list->currentItem() ? list->currentItem()->data(Qt::UserRole).toUrl() : QUrl(); };
    auto updateControls = [&] {
        copy->setEnabled(!selection().isEmpty());
        remove->setEnabled(!selection().isEmpty());
        refresh->setEnabled(!m_library.repos.isEmpty() && !m_inFlight);
        follow->setEnabled(!link->text().trimmed().isEmpty());
    };
    auto fill = [&] {
        const auto previous = selection();
        list->clear();
        int row = 0;
        for (const auto& repo : std::as_const(m_library.repos)) {
            const auto status = m_status.value(repo.url, tr("Saved list"));
            const auto count = repo.keys.size() == 1 ? tr("1 pack") : tr("%1 packs").arg(repo.keys.size());
            const auto text = tr("%1  ·  %2\n%3\n%4").arg(repo.name, count, repo.url.toString(), status);
            auto* item = new QListWidgetItem(text, list);
            item->setToolTip(text.toHtmlEscaped());
            item->setData(Qt::UserRole, repo.url);
            if (repo.url == previous)
                row = list->count() - 1;
        }
        if (list->count() == 0) {
            auto* item = new QListWidgetItem(tr("Paste a direct .json or .bluegoose URL. For a public GitHub repo, put bluegoose.json at "
                                                "its root and paste the repo URL."),
                                             list);
            item->setFlags(Qt::NoItemFlags);
        } else
            list->setCurrentRow(row);
        updateControls();
    };
    connect(this, &PackHome::repoStatusChanged, &dialog, fill);
    connect(list, &QListWidget::currentRowChanged, &dialog, updateControls);
    connect(link, &QLineEdit::textChanged, &dialog, updateControls);
    connect(controls, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(refresh, &QPushButton::clicked, this, &PackHome::refreshRepos);
    connect(copy, &QPushButton::clicked, &dialog, [&] { QApplication::clipboard()->setText(selection().toString(QUrl::FullyEncoded)); });
    connect(remove, &QPushButton::clicked, &dialog, [&] {
        const auto url = selection();
        if (QMessageBox::question(&dialog, tr("Unfollow repo?"),
                                  tr("Stop checking this repository for new packs? Your library entries, hidden packs, artwork and "
                                     "installations will stay. Each pack keeps its own update link."),
                                  QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
            return;
        auto next = m_library;
        const auto index = next.indexOf(url);
        if (index < 0)
            return;
        next.repos.removeAt(index);
        if (!commitLibrary(next))
            return;
        ++m_generation[url];
        m_pending.removeAll(url);
        m_failures.remove(url);
        m_status.remove(url);
        emit repoStatusChanged();
        if (!m_detail)
            m_redraw.start(120);
    });
    QUrl url;
    connect(follow, &QPushButton::clicked, &dialog, [&] {
        url = repositoryIndex(QUrl(link->text().trimmed(), QUrl::StrictMode));
        if (!isRepoUrl(url)) {
            QMessageBox::warning(&dialog, tr("Check the link"),
                                 tr("Use a direct HTTPS collection link or a public GitHub repository with bluegoose.json at its root."));
            return;
        }
        if (const int row = m_library.indexOf(url); row >= 0) {
            list->setCurrentRow(row);
            link->clear();
            return;
        }
        dialog.accept();
    });
    fill();
    if (dialog.exec() == QDialog::Accepted)
        importUrl(url, true);
}

void PackHome::hidePack(const Pack& pack)
{
    auto next = m_library;
    next.hidden.insert(pack.key());
    if (commitLibrary(next))
        reloadView();
}

void PackHome::hiddenPacks()
{
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Hidden packs"));
    dialog.resize(570, 390);
    auto* layout = new QVBoxLayout(&dialog);
    auto* hint = new QLabel(tr("Hiding only affects Blue Goose home. Choose which packs to show again."));
    hint->setWordWrap(true);
    layout->addWidget(hint);
    auto* list = new QListWidget;
    for (const auto& pack : std::as_const(m_hidden)) {
        auto* item = new QListWidgetItem(pack.title + "\n" + pack.genre(), list);
        item->setCheckState(Qt::Unchecked);
        item->setData(Qt::UserRole, pack.key());
    }
    layout->addWidget(list);
    auto* controls = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    controls->button(QDialogButtonBox::Ok)->setText(tr("Show selected"));
    auto* all = controls->addButton(tr("Show all"), QDialogButtonBox::ActionRole);
    layout->addWidget(controls);
    connect(controls, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(controls, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(all, &QPushButton::clicked, &dialog, [&] {
        for (int i = 0; i < list->count(); ++i)
            list->item(i)->setCheckState(Qt::Checked);
        dialog.accept();
    });
    if (dialog.exec() != QDialog::Accepted)
        return;
    auto next = m_library;
    for (int i = 0; i < list->count(); ++i)
        if (list->item(i)->checkState() == Qt::Checked)
            next.hidden.remove(list->item(i)->data(Qt::UserRole).toString());
    if (next.hidden != m_library.hidden && commitLibrary(next))
        reloadView();
}

void PackHome::uninstall(Pack pack)
{
    if (!pack.portable() || pack.updateLink().isEmpty())
        return;
    auto* inst = installed(pack);
    if (!inst)
        return;
    const auto id = inst->id();
    const auto uuid = inst->uuid();
    auto safe = [&] {
        auto* current = installed(pack);
        if (!current || current->id() != id || current->uuid() != uuid || current->isRunning() || current->window() ||
            current->launchController() || current->getPackProfile()->getCurrentTask()) {
            QMessageBox::warning(this, tr("Cannot uninstall"),
                                 tr("Close the game and its editor, wait for pending updates, then try again."));
            return false;
        }
        return true;
    };
    if (!safe())
        return;
    QMessageBox question(QMessageBox::Warning, tr("Uninstall pack?"),
                         tr("Move the whole instance of “%1” to the system Trash?").arg(pack.title), QMessageBox::Cancel, this);
    question.setTextFormat(Qt::PlainText);
    question.setInformativeText(
        tr("This includes worlds, screenshots, settings and extra mods. Back up anything you want to keep first. Reinstalling creates a "
           "fresh instance. The library entry, star and artwork stay here."));
    question.setDetailedText(inst->instanceRoot());
    auto* confirm = question.addButton(tr("Move to Trash"), QMessageBox::DestructiveRole);
    question.setDefaultButton(QMessageBox::Cancel);
    question.exec();
    if (question.clickedButton() != confirm || !safe() || !checkLinkedInstances(id, this, tr("Uninstalling")) || !safe())
        return;
    auto* instances = APPLICATION->instances();
    const auto group = instances->getInstanceGroup(id);
    if (!instances->trashInstance(id)) {
        if (!group.isEmpty())
            instances->setInstanceGroup(id, group);
        QMessageBox::warning(this, tr("Cannot uninstall"),
                             tr("Could not move the instance to Trash. No permanent deletion was attempted."));
        return;
    }
    instances->loadList();
    emit packTrashed();
    reloadView(true);
}

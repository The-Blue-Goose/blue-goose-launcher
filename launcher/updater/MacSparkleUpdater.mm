// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Kenneth Chew <kenneth.c0@protonmail.com>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "MacSparkleUpdater.h"

#include "Application.h"

#include <Cocoa/Cocoa.h>
#include <Sparkle/Sparkle.h>

#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QTimer>

@interface UpdaterObserver : NSObject

@property(nonatomic, readonly) SPUUpdater* updater;

/// A callback to run when the state of `canCheckForUpdates` for the `updater` changes.
@property(nonatomic, copy) void (^callback)(bool);

- (id)initWithUpdater:(SPUUpdater*)updater;

@end

@implementation UpdaterObserver

- (id)initWithUpdater:(SPUUpdater*)updater {
    self = [super init];
    _updater = updater;
    [self addObserver:self forKeyPath:@"updater.canCheckForUpdates" options:NSKeyValueObservingOptionNew context:nil];

    return self;
}

- (void)observeValueForKeyPath:(NSString*)keyPath
                      ofObject:(id)object
                        change:(NSDictionary<NSKeyValueChangeKey, id>*)change
                       context:(void*)context {
    if ([keyPath isEqualToString:@"updater.canCheckForUpdates"]) {
        bool canCheck = [change[NSKeyValueChangeNewKey] boolValue];
        self.callback(canCheck);
    }
}

@end

@interface UpdaterDelegate : NSObject <SPUUpdaterDelegate>

@property(nonatomic, copy) NSSet<NSString*>* allowedChannels;
@property(nonatomic, retain) NSURL* privateFeedURL;
@property(nonatomic, copy) NSString* assetPathPrefix;

@end

@implementation UpdaterDelegate

- (NSSet<NSString*>*)allowedChannelsForUpdater:(SPUUpdater*)updater {
    return _allowedChannels;
}

- (void)dealloc {
    [_allowedChannels release];
    [_privateFeedURL release];
    [_assetPathPrefix release];
    [super dealloc];
}

- (NSString*)feedURLStringForUpdater:(SPUUpdater*)updater {
    NSString* privateURL = self.privateFeedURL.absoluteString;
    return privateURL != nil ? privateURL : [[NSBundle mainBundle] objectForInfoDictionaryKey:@"SUFeedURL"];
}

- (BOOL)updater:(SPUUpdater*)updater mayPerformUpdateCheck:(SPUUpdateCheck)updateCheck error:(NSError**)error {
    if (self.privateFeedURL == nil || updater.httpHeaders[@"Authorization"] != nil) {
        return YES;
    }
    if (error != nullptr) {
        *error = [NSError errorWithDomain:@"BlueGoosePrivateUpdates" code:1 userInfo:@{
            NSLocalizedDescriptionKey: @"Sign in with GitHub CLI using an account with access to Blue Goose, then reopen the launcher."
        }];
    }
    return NO;
}

- (void)updater:(SPUUpdater*)updater willDownloadUpdate:(SUAppcastItem*)item withRequest:(NSMutableURLRequest*)request {
    if (self.privateFeedURL == nil) {
        return;
    }
    NSURL* url = request.URL;
    if ([url.scheme isEqualToString:@"https"] && [url.host isEqualToString:@"api.github.com"] && url.port == nil &&
        [url.path hasPrefix:self.assetPathPrefix]) {
        [request setValue:updater.httpHeaders[@"Authorization"] forHTTPHeaderField:@"Authorization"];
        [request setValue:@"application/octet-stream" forHTTPHeaderField:@"Accept"];
    } else {
        [request setValue:nil forHTTPHeaderField:@"Authorization"];
    }
}

@end

class MacSparkleUpdater::Private {
   public:
    SPUStandardUpdaterController* updaterController;
    UpdaterObserver* updaterObserver;
    UpdaterDelegate* updaterDelegate;
    NSAutoreleasePool* autoReleasePool;
};

MacSparkleUpdater::MacSparkleUpdater() {
    priv = new MacSparkleUpdater::Private();

    // Enable Cocoa's memory management.
    NSApplicationLoad();
    priv->autoReleasePool = [[NSAutoreleasePool alloc] init];

    // Delegate is used for setting/getting allowed update channels.
    priv->updaterDelegate = [[UpdaterDelegate alloc] init];
    NSString* configuredFeed = [[NSBundle mainBundle] objectForInfoDictionaryKey:@"SUFeedURL"];
    NSURL* feedURL = [NSURL URLWithString:configuredFeed];
    NSString* feedPath = feedURL.path;
    // Sparkle sets its appcast Accept header, so use GitHub's raw endpoint instead of content negotiation.
    NSString* feedSuffix = @"/refs/heads/main/updates/macos.xml";
    const bool privateFeed = [[[NSBundle mainBundle] objectForInfoDictionaryKey:@"BlueGoosePrivateUpdates"] boolValue] &&
                             [feedURL.scheme isEqualToString:@"https"] && [feedURL.host isEqualToString:@"raw.githubusercontent.com"] &&
                             feedURL.port == nil && [feedPath hasSuffix:feedSuffix];
    if (privateFeed) {
        priv->updaterDelegate.privateFeedURL = feedURL;
        NSString* repositoryPath = [feedPath substringToIndex:feedPath.length - feedSuffix.length];
        priv->updaterDelegate.assetPathPrefix = [NSString stringWithFormat:@"/repos%@/releases/assets/", repositoryPath];
    }

    // Controller is the interface for actually doing the updates.
    priv->updaterController = [[SPUStandardUpdaterController alloc] initWithStartingUpdater:!privateFeed
                                                                            updaterDelegate:priv->updaterDelegate
                                                                         userDriverDelegate:nil];

    priv->updaterObserver = [[UpdaterObserver alloc] initWithUpdater:priv->updaterController.updater];
    // Use KVO to run a callback that emits a Qt signal when `canCheckForUpdates` changes, so the UI can respond accordingly.
    priv->updaterObserver.callback = ^(bool canCheck) {
      emit canCheckForUpdatesChanged(canCheck);
    };

    if (!privateFeed) {
        return;
    }

    // Finder-launched apps may not inherit the shell's Homebrew PATH.
    auto searchPaths = qEnvironmentVariable("PATH").split(u':', Qt::SkipEmptyParts);
    searchPaths.append({ QStringLiteral("/opt/homebrew/bin"), QStringLiteral("/usr/local/bin") });
    const auto gh = QStandardPaths::findExecutable(QStringLiteral("gh"), searchPaths);
    if (gh.isEmpty()) {
        [priv->updaterController startUpdater];
        return;
    }

    auto* auth = new QProcess(this);
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert(QStringLiteral("GH_PROMPT_DISABLED"), QStringLiteral("1"));
    auth->setProcessEnvironment(environment);
    connect(auth, &QProcess::finished, this, [this, auth](int code, QProcess::ExitStatus status) {
        if (code == 0 && status == QProcess::NormalExit) {
            const auto token = QString::fromLatin1(auth->readAllStandardOutput().trimmed());
            if (!token.isEmpty()) {
                priv->updaterController.updater.httpHeaders = @{
                    @"Authorization": [@"Bearer " stringByAppendingString:token.toNSString()]
                };
            }
        }
        [priv->updaterController startUpdater];
        auth->deleteLater();
    });
    connect(auth, &QProcess::errorOccurred, this, [this, auth](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            [priv->updaterController startUpdater];
            auth->deleteLater();
        }
    });
    auth->start(gh, { QStringLiteral("auth"), QStringLiteral("token"), QStringLiteral("--hostname"), QStringLiteral("github.com") });
    QTimer::singleShot(5000, auth, [auth] { auth->kill(); });
}

MacSparkleUpdater::~MacSparkleUpdater() {
    [priv->updaterObserver removeObserver:priv->updaterObserver forKeyPath:@"updater.canCheckForUpdates"];

    [priv->updaterController release];
    [priv->updaterObserver release];
    [priv->updaterDelegate release];
    [priv->autoReleasePool release];
    delete priv;
}

void MacSparkleUpdater::checkForUpdates() {
    [priv->updaterController checkForUpdates:nil];
}

bool MacSparkleUpdater::getAutomaticallyChecksForUpdates() {
    return priv->updaterController.updater.automaticallyChecksForUpdates;
}

double MacSparkleUpdater::getUpdateCheckInterval() {
    return priv->updaterController.updater.updateCheckInterval;
}

QSet<QString> MacSparkleUpdater::getAllowedChannels() {
    // Convert NSSet<NSString> -> QSet<QString>
    __block QSet<QString> channels;
    [priv->updaterDelegate.allowedChannels enumerateObjectsUsingBlock:^(NSString* channel, BOOL* stop) {
      channels.insert(QString::fromNSString(channel));
    }];
    return channels;
}

bool MacSparkleUpdater::getBetaAllowed() {
    return getAllowedChannels().contains("beta");
}

void MacSparkleUpdater::setAutomaticallyChecksForUpdates(bool check) {
    priv->updaterController.updater.automaticallyChecksForUpdates = check ? YES : NO;  // make clang-tidy happy
}

void MacSparkleUpdater::setUpdateCheckInterval(double seconds) {
    priv->updaterController.updater.updateCheckInterval = seconds;
}

void MacSparkleUpdater::clearAllowedChannels() {
    priv->updaterDelegate.allowedChannels = [NSSet set];
}

void MacSparkleUpdater::setAllowedChannel(const QString& channel) {
    if (channel.isEmpty()) {
        clearAllowedChannels();
        return;
    }

    NSSet<NSString*>* nsChannels = [NSSet setWithObject:channel.toNSString()];
    priv->updaterDelegate.allowedChannels = nsChannels;
}

void MacSparkleUpdater::setAllowedChannels(const QSet<QString>& channels) {
    if (channels.isEmpty()) {
        clearAllowedChannels();
        return;
    }

    QString channelsConfig = "";
    // Convert QSet<QString> -> NSSet<NSString>
    NSMutableSet<NSString*>* nsChannels = [NSMutableSet setWithCapacity:channels.count()];
    for (const QString& channel : channels) {
        [nsChannels addObject:channel.toNSString()];
        channelsConfig += channel + " ";
    }

    priv->updaterDelegate.allowedChannels = nsChannels;
}

void MacSparkleUpdater::setBetaAllowed(bool allowed) {
    if (allowed) {
        setAllowedChannel("beta");
    } else {
        clearAllowedChannels();
    }
}

/**
 * SPDX-FileCopyrightText: 2021-2026 EasyCoding Team and contributors
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
*/

/**
 * @file trayicon/trayicon.cpp
 * Contains the TrayIcon class implementation.
*/

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QDialog>
#include <QMenu>
#include <QString>
#include <QSystemTrayIcon>
#include <QThread>
#include <QTimer>
#include <QWidget>

#include "about/about.h"
#include "appconstants/appconstants.h"
#include "guihelpers/guihelpers.h"
#include "notificationsmanager/notificationsmanager.h"
#include "servicemanager/servicemanager.h"
#include "settings/settings.h"
#include "settingsmanager/settingsmanager.h"
#include "trayicon/trayicon.h"
#include "tunedmanager/tunedmanager.h"
#include "tunedtypes/tunedtypes.h"

TrayIcon::TrayIcon(QWidget* parent) : QWidget(parent)
{
    initializeSettings();
    initializeNotifications();
    setNotificationsMode();
    initializeService();
    initializeTuned();
    checkTunedRunning();
    setTrayIcon();
    markCurrentProfile();
    markAutoProfileMode();
    markServiceMode();
    subscribeToEvents();
}

void TrayIcon::initializeSettings()
{
    settings = new SettingsManager(this);
}

void TrayIcon::initializeNotifications()
{
    notifications = new NotificationsManager(this);
}

void TrayIcon::initializeService()
{
    serviceManager = ServiceManager::Create(this);
}

void TrayIcon::initializeTuned()
{
    tunedManager = new TunedManager(this);
}

void TrayIcon::tryToStartTuned()
{
    if (serviceManager->Start())
    {
        // Sleep to allow Tuned service to be initialized correctly.
        QThread::sleep(AppConstants::SleepTime());
    }
    else
    {
        notifications->ShowNotification(tr("Startup error"), tr("Cannot start Tuned service via D-Bus call. Terminating."));
        exitApplication();
    }
}

void TrayIcon::checkServiceRunning()
{
    if (!serviceManager->IsSupported())
    {
        notifications->ShowNotification(tr("Startup error"), tr("Tuned service is not running and the service control feature is not available. Terminating."));
        exitApplication();
    }
    else if (!serviceManager->IsRunning())
    {
        tryToStartTuned();
    }
}

void TrayIcon::serviceEnable()
{
    if (tunedManager->Enable())
    {
        markServiceMode();
        notifications->ShowNotification(tr("Service control"), tr("The service has been successfully enabled! All profile optimizations and tweaks have been applied."));
    }
    else
    {
        notifications->ShowNotification(tr("Service control error"), tr("Failed to enable the service! Current settings remain unchanged."));
    }
}

void TrayIcon::serviceDisable()
{
    if (tunedManager->Disable())
    {
        markServiceMode();
        notifications->ShowNotification(tr("Service control"), tr("The service has been successfully disabled! All profile optimizations and tweaks have been restored to default values."));
    }
    else
    {
        notifications->ShowNotification(tr("Service control error"), tr("Failed to disable the service! Current settings remain unchanged."));
    }
}

void TrayIcon::serviceReload()
{
    if (tunedManager->Reload())
        notifications->ShowNotification(tr("Service control"), tr("The service configuration has been successfully reloaded!"));
    else
        notifications->ShowNotification(tr("Service control error"), tr("Failed to reload the service configuration! Current settings remain unchanged."));
}

void TrayIcon::serviceShutdown()
{
    if (tunedManager->Shutdown())
    {
        markAutoProfileMode();
        markServiceMode();
        notifications->ShowNotification(tr("Service control"), tr("The service has been successfully shut down! All profile optimizations and tweaks have been restored to default values, and the active profile has been unloaded."));
    }
    else
    {
        notifications->ShowNotification(tr("Service control error"), tr("Failed to shut down the service! Current settings remain unchanged."));
    }
}

void TrayIcon::checkTunedRunning()
{
    if (!tunedManager->IsRunning())
        checkServiceRunning();
}

void TrayIcon::Show()
{
    // Showing icon...
    trayIcon->show();
}

void TrayIcon::setTrayIcon()
{
    // Setting tray icon...
    trayIcon = new QSystemTrayIcon(this);
    trayIcon->setIcon(GuiHelpers::GetApplicationIcon());
    trayIcon->setContextMenu(createTrayIconMenu());
    trayIcon->setToolTip(AppConstants::ProductName());
}

void TrayIcon::subscribeToEvents()
{
    connect(tunedManager, &TunedManager::ProfileChangedSignal, this, &TrayIcon::profileChangedEvent);
}

QAction* TrayIcon::getProfileAction(const QString& profile)
{
    if (profile.isEmpty()) return nullptr;
    for (const auto& action : profileActions->actions())
    {
        if (action && action->text() == profile)
            return action;
    }
    return nullptr;
}

void TrayIcon::resetCurrentProfile()
{
    QAction* checkedAction = profileActions->checkedAction();
    if (checkedAction)
        checkedAction->setChecked(false);
}

void TrayIcon::setCurrentProfile(const QString& profile)
{
    if (profileActions)
    {
        profileActions->setDisabled(false);
        QAction* profileAction = getProfileAction(profile);
        if (profileAction)
            profileAction->setChecked(true);
        else
            resetCurrentProfile();
    }
}

void TrayIcon::setProfileExplicitly()
{
    if (tunedManager->IsProfileEmpty())
        tunedManager->SetProfileModeAuto();
}

void TrayIcon::markCurrentProfile()
{
    setCurrentProfile(tunedManager->GetActiveProfile());
}

void TrayIcon::setAutoProfileMode(const bool autoMode)
{
    if (autoProfileAction)
    {
        autoProfileAction->setChecked(autoMode);
        autoProfileAction->setDisabled(autoMode);
    }
}

void TrayIcon::markAutoProfileMode()
{
    setAutoProfileMode(tunedManager->IsProfileModeAuto());
}

void TrayIcon::markServiceMode()
{
    if (profileActions && autoProfileAction)
    {
        const bool mode = !tunedManager->IsProfileRunning();
        profileActions->setDisabled(mode);
        if (mode)
        {
            if (tunedManager->IsProfileEmpty())
                resetCurrentProfile();
            autoProfileAction->setDisabled(mode);
        }
    }
}

void TrayIcon::setNotificationsMode()
{
    notifications->SetNotificationSoundMode(settings->GetSoundEnabled());
}

void TrayIcon::exitApplication()
{
    QTimer::singleShot(AppConstants::TimerDelay(), qApp, &QApplication::quit);
}

void TrayIcon::profileChangedEvent(const QString& profile, const bool result, const QString& message)
{
    if (result)
    {
        const bool autoMode = tunedManager->IsProfileModeAuto();
        setCurrentProfile(profile);
        setAutoProfileMode(autoMode);
        if (autoMode)
            notifications->ShowNotification(tr("Profile auto-selected"), tr("The active profile was automatically switched to <b>%1</b>.").arg(profile));
        else
            notifications->ShowNotification(tr("Profile switched"), tr("The active profile was switched to <b>%1</b>.").arg(profile));
    }
    else
    {
        notifications->ShowNotification(tr("Profile switch error"), message);
    }
}

QMenu* TrayIcon::createServiceControlSubmenu(QWidget* parent)
{
    QMenu* trayIconServiceControl = new QMenu(parent);
    trayIconServiceControl->setTitle(tr("Service control"));

    QAction* enableAction = new QAction(tr("Enable the service"), trayIconServiceControl);
    connect(enableAction, &QAction::triggered, this, &TrayIcon::serviceEnableEvent);
    trayIconServiceControl->addAction(enableAction);

    QAction* disableAction = new QAction(tr("Disable the service"), trayIconServiceControl);
    connect(disableAction, &QAction::triggered, this, &TrayIcon::serviceDisableEvent);
    trayIconServiceControl->addAction(disableAction);

    QAction* reloadAction = new QAction(tr("Reload the service"), trayIconServiceControl);
    connect(reloadAction, &QAction::triggered, this, &TrayIcon::serviceReloadEvent);
    trayIconServiceControl->addAction(reloadAction);

    QAction* shutdownAction = new QAction(tr("Shut down the service"), trayIconServiceControl);
    connect(shutdownAction, &QAction::triggered, this, &TrayIcon::serviceShutdownEvent);
    trayIconServiceControl->addAction(shutdownAction);

    return trayIconServiceControl;
}

QActionGroup* TrayIcon::createProfilesMenuGroup(QWidget* parent)
{
    QActionGroup* trayIconGroup = new QActionGroup(parent);
    trayIconGroup->setExclusive(true);
    connect(trayIconGroup, &QActionGroup::triggered, this, &TrayIcon::profileSelectedEvent);

    for (const QString& profile : tunedManager->GetAvailableProfiles())
    {
        QAction* profileAction = new QAction(profile, trayIconGroup);
        profileAction->setCheckable(true);
    }

    return trayIconGroup;
}

QMenu* TrayIcon::createProfilesSubmenu(QWidget* parent)
{
    QMenu* trayIconProfiles = new QMenu(parent);
    trayIconProfiles->setTitle(tr("Active profile"));
    QActionGroup* trayIconActions = createProfilesMenuGroup(trayIconProfiles);
    trayIconProfiles->addActions(trayIconActions->actions());
    profileActions = trayIconActions;
    return trayIconProfiles;
}

QAction* TrayIcon::createAutoProfileAction(QWidget* parent)
{
    QAction* autoProfile = new QAction(tr("Auto-select profile"), parent);
    autoProfile->setCheckable(true);
    connect(autoProfile, &QAction::triggered, this, &TrayIcon::profileAutoSelectedEvent);
    autoProfileAction = autoProfile;
    return autoProfile;
}

QAction* TrayIcon::createAboutAction(QWidget* parent)
{
    QAction* aboutAction = new QAction(tr("About..."), parent);
    connect(aboutAction, &QAction::triggered, this, &TrayIcon::showAboutEvent);
    return aboutAction;
}

QAction* TrayIcon::createSettingsAction(QWidget* parent)
{
    QAction* settingsAction = new QAction(tr("Settings..."), parent);
    connect(settingsAction, &QAction::triggered, this, &TrayIcon::showSettingsEvent);
    return settingsAction;
}

QAction* TrayIcon::createQuitAction(QWidget* parent)
{
    QAction* quitAction = new QAction(tr("Quit"), parent);
    connect(quitAction, &QAction::triggered, this, &TrayIcon::exitEvent);
    return quitAction;
}

QMenu* TrayIcon::createTrayIconMenu()
{
    QMenu* trayIconMenu = new QMenu(this);
    trayIconMenu->addAction(createAutoProfileAction(trayIconMenu));
    trayIconMenu->addMenu(createProfilesSubmenu(trayIconMenu));
    trayIconMenu->addSeparator();
    trayIconMenu->addMenu(createServiceControlSubmenu(trayIconMenu));
    trayIconMenu->addAction(createSettingsAction(trayIconMenu));
    trayIconMenu->addAction(createAboutAction(trayIconMenu));
    trayIconMenu->addSeparator();
    trayIconMenu->addAction(createQuitAction(trayIconMenu));
    return trayIconMenu;
}

void TrayIcon::profileAutoSelectedEvent(const bool autoMode)
{
    if (autoMode)
    {
        const QTunedResult result = tunedManager->SetProfileModeAuto();
        if (!result.Success)
        {
            setAutoProfileMode(false);
            notifications->ShowNotification(tr("Profile auto-selection error"), tr("Failed to enable profile auto-selection: %1").arg(result.Message));
        }
    }
}

void TrayIcon::profileSelectedEvent(QAction* action)
{
    const QTunedResult result = tunedManager->SetActiveProfile(action->text());
    if (!result.Success)
        notifications->ShowNotification(tr("Profile switch error"), tr("Failed to switch the active profile: %1").arg(result.Message));
}

void TrayIcon::serviceEnableEvent()
{
    if (!tunedManager->IsProfileRunning())
    {
        setProfileExplicitly();
        serviceEnable();
    }
    else
    {
        notifications->ShowNotification(tr("Service control"), tr("The service is already enabled! No actions performed."));
    }
}

void TrayIcon::serviceDisableEvent()
{
    if (tunedManager->IsProfileRunning())
        serviceDisable();
    else
        notifications->ShowNotification(tr("Service control"), tr("The service is already disabled! No actions performed."));
}

void TrayIcon::serviceReloadEvent()
{
    serviceReload();
}

void TrayIcon::serviceShutdownEvent()
{
    if (tunedManager->IsProfileRunning() || !tunedManager->IsProfileEmpty())
        serviceShutdown();
    else
        notifications->ShowNotification(tr("Service control"), tr("The service is already shut down! No actions performed."));
}

void TrayIcon::showSettingsEvent()
{
    Settings* settingsForm = new Settings(this);
    if (settingsForm->exec() == QDialog::Accepted)
    {
        setNotificationsMode();
        notifications->ShowNotification(tr("Settings saved"), tr("The application settings have been saved successfully!"));
    }
}

void TrayIcon::showAboutEvent()
{
    About* aboutForm = new About(this);
    aboutForm->exec();
}

void TrayIcon::exitEvent()
{
    qApp->quit();
}

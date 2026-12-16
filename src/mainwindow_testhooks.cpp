/**
 * @licence app begin@
 * Copyright (C) 2011-2012  BMW AG
 *
 * This file is part of COVESA Project Dlt Viewer.
 *
 * Contributions are licensed to the COVESA Alliance under one or more
 * Contribution License Agreements.
 *
 * \copyright
 * This Source Code Form is subject to the terms of the
 * Mozilla Public License, v. 2.0. If a  copy of the MPL was not distributed with
 * this file, You can obtain one at http://mozilla.org/MPL/2.0/.
 *
 * \file mainwindow_testhooks.cpp
 * For further information see http://www.covesa.global/.
 * @licence end@
 */

#include "filtergrouplogs.h"
#include "qdltfileprojection.h"
#include <algorithm>
#include <QMimeData>
#include <QTreeView>
#include <QFileDialog>
#include <QProgressDialog>
#include <QTemporaryFile>
#include <QPluginLoader>
#include <QPushButton>
#include <QKeyEvent>
#include <QClipboard>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QFileSystemModel>
#include <QLineEdit>
#include <QCheckBox>
#include <QGroupBox>
#include <QTabWidget>
#include <QUrl>
#include <QDateTime>
#include <QHash>
#include <QLabel>
#include <QInputDialog>
#include <QByteArray>
#include <QSet>
#include <QSysInfo>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QNetworkProxyFactory>
#include <QNetworkInterface>
#include <QSortFilterProxyModel>
#include <QDesktopServices>
#include <QProcess>
#include <QStyleFactory>
#include <QTextStream>
#include <QTemporaryFile>
#include <QtEndian>
#include <QDir>
#include <QDirIterator>
#include <QThread>
#include <QTableWidget>
#include <QToolButton>
#include <QPainter>

#if defined(_MSC_VER)
#include <io.h>
#include <WinSock.h>
#endif

#include "mainwindow.h"
#include "ecudialog.h"
#include "applicationdialog.h"
#include "contextdialog.h"
#include "multiplecontextdialog.h"
#include "plugindialog.h"
#include "settingsdialog.h"
#include "injectiondialog.h"
#include "feedbacksubmission.h"
#include "version.h"
#include "dltfileutils.h"
#include "dltuiutils.h"
#include "qdltexporter.h"
#include "qdltimporter.h"
#include "jumptodialog.h"
#include "fieldnames.h"
#include "tablemodel.h"
#include "qdltoptmanager.h"
#include "qdltctrlmsg.h"
#include "qdltfileprojection.h"
#include <qdltmsgwrapper.h>
#include "ecutree.h"
#include "updatechecker.h"
#include "filespliting.h"

/*
* Hooks for GUI automation (used by the DLT Test Robot plugin through the Qt meta-object system).
* They are only reachable if the plugin is loaded and started; the viewer itself never calls them.
*/

bool MainWindow::setupTestUdpEcu(int port)
{
    if(port <= 0 || !project.ecu)
        return false;
    const QString udpEcuId = (port == 3490) ? QStringLiteral("UDP1") : QStringLiteral("UDP_%1").arg(port);
    auto *ecu = new EcuItem(nullptr);
    ecu->id = udpEcuId;
    ecu->description = QStringLiteral("Feature Show localhost UDP (%1)").arg(udpEcuId);
    ecu->interfacetype = EcuItem::INTERFACETYPE_UDP;
    ecu->setHostname(QStringLiteral("127.0.0.1"));
    ecu->setUdpport(static_cast<unsigned int>(port));
    ecu->setEthIF(QStringLiteral("AnyIP"));
    ecu->update();
    project.ecu->addTopLevelItem(ecu);
    project.ecu->setCurrentItem(ecu);
    connectECU(ecu);
    return true;
}

bool MainWindow::setupTestTcpEcu(int port)
{
    if(port <= 0 || !project.ecu)
        return false;

    const QString replayEcuId = (port == 3590) ? QStringLiteral("TCP1")
                              : (port == 3592) ? QStringLiteral("TCP2")
                              : QStringLiteral("TCP_%1").arg(port);
    EcuItem *ecu = nullptr;
    for(int row = 0; row < project.ecu->topLevelItemCount(); ++row)
    {
        auto *candidate = static_cast<EcuItem *>(project.ecu->topLevelItem(row));
        if(candidate && (candidate->id == replayEcuId || candidate->id == QStringLiteral("TCP_REPLAY_%1").arg(port)))
        {
            ecu = candidate;
            disconnectECU(ecu);
            break;
        }
    }
    if(!ecu)
    {
        ecu = new EcuItem(nullptr);
        project.ecu->addTopLevelItem(ecu);
    }
    ecu->id = replayEcuId;
    ecu->description = QStringLiteral("Manual DLT Replay target: TCP 127.0.0.1:%1 (%2)").arg(port).arg(replayEcuId);
    ecu->interfacetype = EcuItem::INTERFACETYPE_TCP;
    ecu->setHostname(QStringLiteral("127.0.0.1"));
    ecu->setIpport(static_cast<unsigned int>(port));
    ecu->update();
    project.ecu->setCurrentItem(ecu);
    connectECU(ecu);
    return true;
}

bool MainWindow::showTestLiveConfig()
{
    if(!project.ecu)
        return false;

    const int configTab = ui->tabWidget->indexOf(ui->tabConfig);
    if(configTab < 0)
        return false;

    ui->tabWidget->setCurrentIndex(configTab);
    project.ecu->expandAll();
    if(project.ecu->selectedItems().isEmpty() && project.ecu->topLevelItemCount() > 0)
        project.ecu->setCurrentItem(project.ecu->topLevelItem(project.ecu->topLevelItemCount() - 1));
    project.ecu->setFocus(Qt::OtherFocusReason);
    return true;
}

bool MainWindow::showTestConfigExportMenu(int visibleMilliseconds)
{
    if(!project.ecu || visibleMilliseconds < 1 || project.ecu->topLevelItemCount() < 1)
        return false;

    const int configTab = ui->tabWidget->indexOf(ui->tabConfig);
    if(configTab < 0)
        return false;
    ui->tabWidget->setCurrentIndex(configTab);

    QList<QTreeWidgetItem *> selectedItems = project.ecu->selectedItems();
    if(selectedItems.count() != 1 || selectedItems.constFirst()->type() != ecu_type)
        project.ecu->setCurrentItem(project.ecu->topLevelItem(project.ecu->topLevelItemCount() - 1));
    QTreeWidgetItem *ecuItem = project.ecu->currentItem();
    if(!ecuItem)
        return false;
    project.ecu->scrollToItem(ecuItem);

    /* Highlight the CSV entry shortly after the popup menu appeared, close the menu after the requested time. */
    QTimer::singleShot(250, this, []() {
        if(auto *popup = qobject_cast<QMenu *>(QApplication::activePopupWidget()))
        {
            const QList<QAction *> entries = popup->actions();
            for(QAction *entry : entries)
            {
                if(entry->text() == QLatin1String("Save IDs as csv"))
                    popup->setActiveAction(entry);
            }
        }
    });
    QTimer::singleShot(visibleMilliseconds, this, []() {
        if(QWidget *popup = QApplication::activePopupWidget())
            popup->close();
    });

    const QRect itemRect = project.ecu->visualItemRect(ecuItem);
    on_configWidget_customContextMenuRequested(itemRect.center());
    return true;
}

bool MainWindow::showTestConfigExportDialog(const QString &filename, int visibleMilliseconds)
{
    if(!project.ecu || filename.isEmpty() || visibleMilliseconds < 1)
        return false;

    const QFileInfo target(filename);
    QFileDialog dialog(this, tr("Save DLT Filters"), target.absolutePath(), tr("Save APID/CTID list (*.csv);;All files (*.*)"));
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setOption(QFileDialog::DontUseNativeDialog, true);
    dialog.selectFile(target.fileName());
    QTimer::singleShot(visibleMilliseconds, &dialog, &QDialog::accept);
    if(dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty())
        return false;
    return exportConfigTreeCsv(dialog.selectedFiles().constFirst());
}

bool MainWindow::showTestLogSplitSettings(double maxFileSizeMB, int visibleMilliseconds)
{
    if(!settingsDlg || maxFileSizeMB < 0 || visibleMilliseconds < 1)
        return false;

    /* Same flow as the Settings menu entry, but the maximum file size is entered by the test and the dialog
       is accepted after the requested time. Settings are applied but not written to the settings file. */
    settingsDlg->writeDlg();
    auto *group = settingsDlg->findChild<QGroupBox *>(QStringLiteral("groupBoxMaxFileSizeMB"));
    auto *edit = settingsDlg->findChild<QLineEdit *>(QStringLiteral("lineEditMaxFileSizeMB"));
    if(!group || !edit)
        return false;
    group->setChecked(maxFileSizeMB > 0);
    if(maxFileSizeMB > 0)
        edit->setText(QString::number(maxFileSizeMB));
    if(auto *tabs = settingsDlg->findChild<QTabWidget *>(QStringLiteral("tabWidget")))
    {
        for(int index = 0; index < tabs->count(); ++index)
        {
            if(tabs->widget(index)->isAncestorOf(group))
                tabs->setCurrentIndex(index);
        }
    }
    /* First half: highlight the neighbouring "Append Date/Time to filename" option (takes effect when the Viewer
       closes, so it is only shown); second half: the file size limit. */
    auto *appendBox = settingsDlg->findChild<QCheckBox *>(QStringLiteral("checkBoxAppendDateTime"));
    if(appendBox && visibleMilliseconds >= 4000)
    {
        appendBox->setStyleSheet(QStringLiteral("background-color: #fff3a0;"));
        appendBox->setFocus(Qt::OtherFocusReason);
        QTimer::singleShot(visibleMilliseconds / 2, settingsDlg, [appendBox, group]() {
            appendBox->setStyleSheet(QString());
            group->setFocus(Qt::OtherFocusReason);
        });
    }
    else
        group->setFocus(Qt::OtherFocusReason);
    QTimer::singleShot(visibleMilliseconds, settingsDlg, &QDialog::accept);
    const int dialogResult = settingsDlg->exec();
    if(appendBox)
        appendBox->setStyleSheet(QString());
    if(dialogResult != QDialog::Accepted)
        return false;
    settingsDlg->readDlg();
    applySettings();
    return true;
}

bool MainWindow::showTestSaveAsDialog(const QString &filename, int visibleMilliseconds)
{
    if(filename.isEmpty() || visibleMilliseconds < 1)
        return false;

    const QFileInfo target(filename);
    QFileDialog dialog(this, tr("Save DLT Log file"), target.absolutePath(), tr("DLT Files (*.dlt);;All files (*.*)"));
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setDefaultSuffix(QStringLiteral("dlt"));
    dialog.setOption(QFileDialog::DontUseNativeDialog, true);
    dialog.selectFile(target.fileName());
    QTimer::singleShot(visibleMilliseconds, &dialog, &QDialog::accept);
    if(dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty())
        return false;
    const QString selected = dialog.selectedFiles().constFirst();
    onSaveAsTriggered(selected);
    return QFileInfo::exists(selected) && outputfile.fileName() == selected;
}

QString MainWindow::testLogFileState() const
{
    return QStringLiteral("temporary=%1 split=%2 maxMB=%3 size=%4 path=%5")
        .arg(outputfileIsTemporary ? 1 : 0)
        .arg(settings->splitlogfile ? 1 : 0)
        .arg(static_cast<double>(settings->fmaxFileSizeMB))
        .arg(outputfile.size())
        .arg(outputfile.fileName());
}

bool MainWindow::setTestLogSplit(bool enabled, double maxFileSizeMB)
{
    /* Restores the persisted split settings after a test changed them. */
    if(maxFileSizeMB < 0.0)
        return false;
    settings->splitlogfile = enabled ? 1 : 0;
    settings->fmaxFileSizeMB = static_cast<float>(maxFileSizeMB);
    return true;
}

static EcuItem *findTestEcu(QTreeWidget *tree, const QString &ecuId)
{
    if(!tree)
        return nullptr;
    for(int row = 0; row < tree->topLevelItemCount(); ++row)
    {
        auto *candidate = static_cast<EcuItem *>(tree->topLevelItem(row));
        if(candidate && candidate->id == ecuId)
            return candidate;
    }
    return nullptr;
}

static QTreeWidgetItem *findTestConfigItem(QTreeWidget *tree, const QString &ecuId, const QString &apid, const QString &ctid)
{
    EcuItem *ecu = findTestEcu(tree, ecuId);
    if(!ecu || apid.isEmpty())
        return ecu;
    for(int appRow = 0; appRow < ecu->childCount(); ++appRow)
    {
        auto *app = static_cast<ApplicationItem *>(ecu->child(appRow));
        if(!app || app->id != apid)
            continue;
        if(ctid.isEmpty())
            return app;
        for(int ctxRow = 0; ctxRow < app->childCount(); ++ctxRow)
        {
            auto *ctx = static_cast<ContextItem *>(app->child(ctxRow));
            if(ctx && ctx->id == ctid)
                return ctx;
        }
    }
    return nullptr;
}

bool MainWindow::selectTestConfigItem(const QString &ecuId, const QString &apid, const QString &ctid)
{
    if(!project.ecu)
        return false;
    QTreeWidgetItem *item = findTestConfigItem(project.ecu, ecuId, apid, ctid);
    if(!item)
        return false;
    const int configTab = ui->tabWidget->indexOf(ui->tabConfig);
    if(configTab >= 0)
        ui->tabWidget->setCurrentIndex(configTab);
    project.ecu->clearSelection();
    for(QTreeWidgetItem *parent = item->parent(); parent; parent = parent->parent())
        parent->setExpanded(true);
    project.ecu->setCurrentItem(item);
    item->setSelected(true);
    project.ecu->scrollToItem(item);
    project.ecu->setFocus(Qt::OtherFocusReason);
    return true;
}

bool MainWindow::sendTestControlRequest(const QString &kind, int logLevel, int traceStatus)
{
    /* Same code path as the DLT menu entries; they act on the selected Config tree item. */
    if(!project.ecu)
        return false;
    const QList<QTreeWidgetItem *> selectedItems = project.ecu->selectedItems();
    if(selectedItems.count() != 1)
        return false;
    if(kind == QLatin1String("getLogInfo") && selectedItems.constFirst()->type() == ecu_type)
        on_action_menuDLT_Get_Log_Info_triggered();
    else if(kind == QLatin1String("getDefaultLogLevel") && selectedItems.constFirst()->type() == ecu_type)
        on_action_menuDLT_Get_Default_Log_Level_triggered();
    else if(kind == QLatin1String("getSoftwareVersion") && selectedItems.constFirst()->type() == ecu_type)
        on_action_menuDLT_Get_Software_Version_triggered();
    else if(kind == QLatin1String("setLogLevel") && selectedItems.constFirst()->type() == context_type)
    {
        auto *context = static_cast<ContextItem *>(selectedItems.constFirst());
        context->loglevel = logLevel;
        context->tracestatus = traceStatus;
        context->update();
        on_action_menuDLT_Set_Log_Level_triggered();
    }
    else
        return false;
    return true;
}

bool MainWindow::showTestInjectionDialog(const QString &apid, const QString &ctid, const QString &serviceId,
                                         const QString &data, bool binary, int visibleMilliseconds)
{
    if(!project.ecu || visibleMilliseconds < 1)
        return false;
    EcuItem *ecuitem = nullptr;
    ApplicationItem *appitem = nullptr;
    ContextItem *conitem = nullptr;
    getSelectedItems(&ecuitem, &appitem, &conitem);
    if(!ecuitem)
        return false;

    /* The real Injection dialog, filled and accepted by the test; the history is not stored. */
    InjectionDialog dlg("", "");
    dlg.updateHistory();
    dlg.setApplicationId(apid);
    dlg.setContextId(ctid);
    dlg.setServiceId(serviceId);
    dlg.setData(data);
    dlg.setDataBinary(binary);
    QTimer::singleShot(visibleMilliseconds, &dlg, &QDialog::accept);
    if(!dlg.exec())
        return false;
    injectionAplicationId = dlg.getApplicationId();
    injectionContextId = dlg.getContextId();
    injectionServiceId = dlg.getServiceId();
    injectionData = dlg.getData();
    injectionDataBinary = dlg.getDataBinary();
    SendInjection(ecuitem);
    return true;
}

bool MainWindow::setTestEcuAutoReconnect(const QString &ecuId, bool enabled)
{
    /* A silent test peer would otherwise be reconnected every few seconds (auto reconnect after no data). */
    EcuItem *ecu = findTestEcu(project.ecu, ecuId);
    if(!ecu)
        return false;
    ecu->autoReconnect = enabled;
    ecu->updateAutoReconnectTimestamp();
    return true;
}

QString MainWindow::testConfigItemState(const QString &ecuId, const QString &apid, const QString &ctid) const
{
    QTreeWidgetItem *item = findTestConfigItem(project.ecu, ecuId, apid, ctid);
    if(!item)
        return QString();
    if(item->type() == ecu_type)
    {
        const auto *ecu = static_cast<EcuItem *>(item);
        return QStringLiteral("kind=ecu connected=%1 status=%2 loglevel=%3 trace=%4")
            .arg(ecu->connected ? 1 : 0).arg(static_cast<int>(ecu->status)).arg(ecu->loglevel).arg(ecu->tracestatus);
    }
    if(item->type() == application_type)
    {
        const auto *app = static_cast<ApplicationItem *>(item);
        return QStringLiteral("kind=app contexts=%1 description=%2").arg(app->childCount()).arg(app->description);
    }
    const auto *ctx = static_cast<ContextItem *>(item);
    return QStringLiteral("kind=ctx status=%1 loglevel=%2 trace=%3 description=%4")
        .arg(static_cast<int>(ctx->status)).arg(ctx->loglevel).arg(ctx->tracestatus).arg(ctx->description);
}

QString MainWindow::testFilterState() const
{
    int count = 0, active = 0, positive = 0, negative = 0, marker = 0;
    for(int num = 0; num < project.filter->topLevelItemCount(); num++)
    {
        const auto *item = static_cast<FilterItem *>(project.filter->topLevelItem(num));
        count++;
        if(item->checkState(0) != Qt::Checked)
            continue;
        active++;
        if(item->filter.isMarker())
            marker++;
        else if(item->filter.isNegative())
            negative++;
        else
            positive++;
    }
    return QStringLiteral("filtersEnabled=%1 count=%2 active=%3 positive=%4 negative=%5 marker=%6")
        .arg(filtersEnabled ? 1 : 0).arg(count).arg(active).arg(positive).arg(negative).arg(marker);
}

bool MainWindow::setTestFiltersEnabled(bool enabled)
{
    /* Same path as the "Enable/Disable Filters" menu action; it also applies the configuration. */
    ui->actionToggle_FiltersEnabled->setChecked(enabled);
    on_actionToggle_FiltersEnabled_triggered(enabled);
    return filtersEnabled == enabled;
}

bool MainWindow::setTestFilterChecked(int index, bool checked)
{
    /* Same as ticking or unticking the check box of one filter in the filter list. */
    if(index < 0 || index >= project.filter->topLevelItemCount())
        return false;
    auto *item = static_cast<FilterItem *>(project.filter->topLevelItem(index));
    item->filter.enableFilter = checked;
    item->update();
    return true;
}

bool MainWindow::saveTestFilters(const QString &filename)
{
    return !filename.isEmpty() && project.SaveFilter(filename);
}

bool MainWindow::showTestAutoMarkSettings(bool fatalError, bool warn, bool marker, int visibleMilliseconds)
{
    if(!settingsDlg || visibleMilliseconds < 1)
        return false;

    /* Same flow as the Settings menu entry, but the automatic marking check boxes are set by the test and the
       dialog is accepted after the requested time. Settings are applied but not written to the settings file. */
    settingsDlg->writeDlg();
    auto *errorBox = settingsDlg->findChild<QCheckBox *>(QStringLiteral("checkBoxAutoMarkFatalError"));
    auto *warnBox = settingsDlg->findChild<QCheckBox *>(QStringLiteral("checkBoxAutoMarkWarn"));
    auto *markerBox = settingsDlg->findChild<QCheckBox *>(QStringLiteral("checkBoxAutoMarkMarker"));
    if(!errorBox || !warnBox || !markerBox)
        return false;
    errorBox->setChecked(fatalError);
    warnBox->setChecked(warn);
    markerBox->setChecked(marker);
    if(auto *tabs = settingsDlg->findChild<QTabWidget *>(QStringLiteral("tabWidget")))
    {
        for(int index = 0; index < tabs->count(); ++index)
        {
            if(tabs->widget(index)->isAncestorOf(errorBox))
                tabs->setCurrentIndex(index);
        }
    }
    errorBox->setFocus(Qt::OtherFocusReason);
    QTimer::singleShot(visibleMilliseconds, settingsDlg, &QDialog::accept);
    if(settingsDlg->exec() != QDialog::Accepted)
        return false;
    settingsDlg->readDlg();
    applySettings();
    ui->tableView->viewport()->update();
    return true;
}

QString MainWindow::testAutoMarkState() const
{
    return QStringLiteral("fatalError=%1 warn=%2 marker=%3")
        .arg(settings->autoMarkFatalError ? 1 : 0).arg(settings->autoMarkWarn ? 1 : 0).arg(settings->autoMarkMarker ? 1 : 0);
}

bool MainWindow::setTestAutoMark(bool fatalError, bool warn, bool marker)
{
    /* Restores the persisted automatic marking settings after a test changed them. */
    settings->autoMarkFatalError = fatalError ? 1 : 0;
    settings->autoMarkWarn = warn ? 1 : 0;
    settings->autoMarkMarker = marker ? 1 : 0;
    ui->tableView->viewport()->update();
    return true;
}

bool MainWindow::enableTestLiveAutoscroll()
{
    if(!ui->actionAutoScroll)
        return false;

    ui->actionAutoScroll->setChecked(true);
    on_actionAutoScroll_triggered(true);
    return settings->autoScroll;
}

bool MainWindow::showTestSelectedEcuSettings(int visibleMilliseconds)
{
    if(!project.ecu || visibleMilliseconds < 1)
        return false;

    QList<QTreeWidgetItem *> selectedItems = project.ecu->selectedItems();
    if(selectedItems.count() != 1 || selectedItems.constFirst()->type() != ecu_type)
        return false;

    auto *ecu = static_cast<EcuItem *>(selectedItems.constFirst());
    EcuDialog dialog(this);
    dialog.setWindowTitle(tr("Live tracing receiver settings (view only)"));
    dialog.setSerialPortList();
    dialog.setHostnameList(recentHostnames);
    dialog.setIPPortList(recentIPPorts);
    dialog.setUDPPortList(recentUDPPorts);
    dialog.setNetworkIFList(ecu->getEthIF());
    dialog.setMulticastAddresses(recent_multicastAddresses);
    dialog.setData(*ecu);
    QTimer::singleShot(visibleMilliseconds, &dialog, &QDialog::reject);
    dialog.exec();
    return true;
}

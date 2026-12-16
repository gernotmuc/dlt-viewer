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
 * \file dummycontrolplugin.cpp
 * For further information see http://www.covesa.global/.
 * @licence end@
 */

#include <QtGui>
#include <QApplication>
#include <QDialog>
#include <QFileInfo>
#include <QFileDialog>
#include <QItemSelectionModel>
#include <QLineEdit>
#include <QStatusBar>
#include <QTableView>
#include <QTabWidget>
#include <QTextStream>
#include <QTimer>
#include <QToolBar>
#include <QTreeWidget>
#include "fieldnames.h"

#include "dlttestrobotplugin.h"

// Options used by the "search" / "searchAll" commands; changed with "searchOptions".
// s_searchCase < 0 leaves the Viewer's persisted case-sensitivity setting untouched.
static bool s_searchRegExp = false;
static bool s_searchHeader = false;
static bool s_searchPayload = true;
static int s_searchCase = -1;

DltTestRobotPlugin::DltTestRobotPlugin()
{
    form = NULL;
    counterMessages = 0;
    counterNonVerboseMessages = 0;
    counterVerboseMessages = 0;
    dltFile = 0;
    dltControl = 0;

    tcpSocket = 0;
    lastSearchRow = -1;

    port = 4490;
}

QString DltTestRobotPlugin::name()
{
    return QString("DLT Test Robot Plugin");
}

QString DltTestRobotPlugin::pluginVersion(){
    return DLT_TEST_ROBOT_PLUGIN_VERSION;
}

QString DltTestRobotPlugin::pluginInterfaceVersion(){
    return PLUGIN_INTERFACE_VERSION;
}

QString DltTestRobotPlugin::description()
{
    return QString();
}

QString DltTestRobotPlugin::error()
{
    return QString();
}

bool DltTestRobotPlugin::loadConfig(QString /* filename */)
{
    return true;
}

bool DltTestRobotPlugin::saveConfig(QString /* filename */)
{
    return true;
}

QStringList DltTestRobotPlugin::infoConfig()
{
    return QStringList();
}

QWidget* DltTestRobotPlugin::initViewer()
{
    form = new DltTestRobot::Form(this);

    start();

    return form;
}

bool DltTestRobotPlugin::initControl(QDltControl *control)
{
    dltControl = control;

    return true;
}

bool DltTestRobotPlugin::initConnections(QStringList list)
{
    ecuList = std::move(list);

    return false;
}

bool DltTestRobotPlugin::controlMsg(int , QDltMsg &)
{
    return false;
}

bool DltTestRobotPlugin::stateChanged(int, QDltConnection::QDltConnectionState, QString) {
    return true;
}

bool DltTestRobotPlugin::autoscrollStateChanged(bool enabled)
{
    Q_UNUSED(enabled)
    return true;
}

void DltTestRobotPlugin::initMessageDecoder(QDltMessageDecoder* pMessageDecoder)
{
    Q_UNUSED(pMessageDecoder);
}

void DltTestRobotPlugin::initMainTableView(QTableView* pTableView)
{
    mainTableView = pTableView;
}

void DltTestRobotPlugin::configurationChanged()
{}

void DltTestRobotPlugin::selectedIdxMsg(int , QDltMsg &) {

}

void DltTestRobotPlugin::selectedIdxMsgDecoded(int , QDltMsg &){

}

void DltTestRobotPlugin::initFileStart(QDltFile *file){
    dltFile = file;
}

void DltTestRobotPlugin::initMsg(int , QDltMsg &){

}
void DltTestRobotPlugin::initMsgDecoded(int , QDltMsg &){

}

void DltTestRobotPlugin::initFileFinish(){

}

void DltTestRobotPlugin::updateFileStart(){

}

void DltTestRobotPlugin::updateMsg(int , QDltMsg &){

}

void DltTestRobotPlugin::updateMsgDecoded(int , QDltMsg &msg)
{
    for(int num=0; num<filterEcuId.size(); num++)
    {
        if(filterEcuId[num]==msg.getEcuid() && filterAppId[num]==msg.getApid() && filterCtxId[num]==msg.getCtid() && tcpSocket)
        {
            QString text = msg.getEcuid() + " " + msg.getApid() + " " + msg.getCtid() + " " + msg.toStringPayload();
            qDebug() << "DltTestRobot: send message" << text;
            text += "\n";
            tcpSocket->write(text.toLatin1());
        }
    }

}
void DltTestRobotPlugin::updateFileFinish(){

}

void DltTestRobotPlugin::readyRead()
{
    // data on was received
    while (tcpSocket && tcpSocket->canReadLine())
    {
        QString text = QString(tcpSocket->readLine());

        if(text.size()>0)
        {
            text.chop(1);

            // line is not empty
            qDebug() << "DltTestRobot: readLine" << text;

            QStringList list = text.split(' ');
            if(list.isEmpty() || list[0].isEmpty())
                continue;

            if(list[0] == "getState")
            {
                const int tableRows = mainTableView && mainTableView->model() ? mainTableView->model()->rowCount() : 0;
                const QTableView *searchResults = mainTableView
                    ? mainTableView->window()->findChild<QTableView *>(QStringLiteral("tableView_SearchIndex"))
                    : nullptr;
                const int searchRows = searchResults && searchResults->model() ? searchResults->model()->rowCount() : 0;
                const int selectedRow = mainTableView && mainTableView->selectionModel() && mainTableView->selectionModel()->currentIndex().isValid()
                    ? mainTableView->selectionModel()->currentIndex().row()
                    : -1;
                sendLine(QStringLiteral("state tableRows=%1 selectedRow=%2 searchRow=%3 searchRows=%4")
                             .arg(tableRows).arg(selectedRow).arg(lastSearchRow).arg(searchRows));
            }
            else if(list[0] == "selectRow")
            {
                bool validRow = false;
                const int row = list.size() == 2 ? list.at(1).toInt(&validRow) : -1;
                if(mainTableView && validRow && mainTableView->model() && row >= 0 && row < mainTableView->model()->rowCount())
                {
                    mainTableView->selectRow(row);
                    mainTableView->scrollTo(mainTableView->model()->index(row, 0));
                    sendLine(QStringLiteral("ack selectRow row=%1").arg(row));
                }
                else
                {
                    sendLine(QStringLiteral("error selectRow invalid"));
                }
            }
            else if(list[0] == "scrollToRow")
            {
                bool validRow = false;
                const int row = list.size() == 2 ? list.at(1).toInt(&validRow) : -1;
                if(mainTableView && validRow && mainTableView->model() && row >= 0 && row < mainTableView->model()->rowCount())
                {
                    mainTableView->scrollTo(mainTableView->model()->index(row, 0), QAbstractItemView::PositionAtCenter);
                    sendLine(QStringLiteral("ack scrollToRow row=%1").arg(row));
                }
                else
                {
                    sendLine(QStringLiteral("error scrollToRow invalid"));
                }
            }
            else if(list[0] == "openSupportedFile")
            {
                const QString fileName = text.mid(QStringLiteral("openSupportedFile").size()).trimmed();
                QObject *mainWindow = mainTableView ? mainTableView->window() : nullptr;
                const bool opened = mainWindow && QFileInfo::exists(fileName);
                if(opened) {
                    QMetaObject::invokeMethod(mainWindow, "openSupportedFile", Qt::DirectConnection, Q_ARG(QString, fileName));
                }
                sendLine(QStringLiteral("ack openSupportedFile opened=%1").arg(opened ? 1 : 0));
            }
            else if(list[0] == "chooseSupportedFile")
            {
                const QString fileName = text.mid(QStringLiteral("chooseSupportedFile").size()).trimmed();
                QObject *mainWindow = mainTableView ? mainTableView->window() : nullptr;
                const bool valid = mainWindow && QFileInfo::exists(fileName);
                if(valid)
                {
                    QFileDialog dialog(qobject_cast<QWidget *>(mainWindow), QStringLiteral("Open DLT / PCAP / MF4 recording"));
                    dialog.setFileMode(QFileDialog::ExistingFile);
                    dialog.setNameFilter(QStringLiteral("DLT / PCAP / MF4 files (*.dlt *.DLT *.pcap *.PCAP *.mf4 *.MF4)"));
                    dialog.setOption(QFileDialog::DontUseNativeDialog, true);
                    dialog.selectFile(fileName);
                    QTimer::singleShot(3500, &dialog, &QDialog::accept);
                    dialog.exec();
                    QMetaObject::invokeMethod(mainWindow, "openSupportedFile", Qt::DirectConnection, Q_ARG(QString, fileName));
                }
                sendLine(QStringLiteral("ack chooseSupportedFile opened=%1").arg(valid ? 1 : 0));
            }
            else if(list[0] == "setupTestUdp" || list[0] == "setupTestTcp")
            {
                bool validPort = false;
                const int port = list.size() == 2 ? list.at(1).toInt(&validPort) : 0;
                QObject *mainWindow = mainTableView ? mainTableView->window() : nullptr;
                bool configured = false;
                if(mainWindow && validPort)
                {
                    const char *method = list[0] == QStringLiteral("setupTestUdp") ? "setupTestUdpEcu" : "setupTestTcpEcu";
                    QMetaObject::invokeMethod(mainWindow, method, Qt::DirectConnection,
                        Q_RETURN_ARG(bool, configured), Q_ARG(int, port));
                }
                sendLine(QStringLiteral("ack %1 configured=%2").arg(list[0]).arg(configured ? 1 : 0));
            }
            else if(list[0] == "showTestLiveConfig" || list[0] == "enableTestLiveAutoscroll")
            {
                QObject *mainWindow = mainTableView ? mainTableView->window() : nullptr;
                bool completed = false;
                if(mainWindow)
                {
                    const char *method = list[0] == QStringLiteral("showTestLiveConfig")
                        ? "showTestLiveConfig" : "enableTestLiveAutoscroll";
                    QMetaObject::invokeMethod(mainWindow, method, Qt::DirectConnection,
                        Q_RETURN_ARG(bool, completed));
                }
                sendLine(QStringLiteral("ack %1 completed=%2").arg(list[0]).arg(completed ? 1 : 0));
            }
            else if(list[0] == "showTestSelectedEcuSettings")
            {
                bool validDuration = false;
                const int visibleMilliseconds = list.size() == 2 ? list.at(1).toInt(&validDuration) : 0;
                QObject *mainWindow = mainTableView ? mainTableView->window() : nullptr;
                bool shown = false;
                if(mainWindow && validDuration)
                {
                    QMetaObject::invokeMethod(mainWindow, "showTestSelectedEcuSettings", Qt::DirectConnection,
                        Q_RETURN_ARG(bool, shown), Q_ARG(int, visibleMilliseconds));
                }
                sendLine(QStringLiteral("ack showTestSelectedEcuSettings shown=%1").arg(shown ? 1 : 0));
            }
            else if(list[0] == "showTestConfigExportMenu")
            {
                bool validDuration = false;
                const int visibleMilliseconds = list.size() == 2 ? list.at(1).toInt(&validDuration) : 0;
                QObject *mainWindow = mainTableView ? mainTableView->window() : nullptr;
                bool shown = false;
                if(mainWindow && validDuration)
                {
                    QMetaObject::invokeMethod(mainWindow, "showTestConfigExportMenu", Qt::DirectConnection,
                        Q_RETURN_ARG(bool, shown), Q_ARG(int, visibleMilliseconds));
                }
                sendLine(QStringLiteral("ack showTestConfigExportMenu shown=%1").arg(shown ? 1 : 0));
            }
            else if(list[0] == "showTestConfigExportDialog")
            {
                const QString rest = text.mid(QStringLiteral("showTestConfigExportDialog").size()).trimmed();
                const int split = rest.indexOf(QLatin1Char(' '));
                bool validDuration = false;
                const int visibleMilliseconds = split > 0 ? rest.left(split).toInt(&validDuration) : 0;
                const QString fileName = split > 0 ? rest.mid(split + 1).trimmed() : QString();
                QObject *mainWindow = mainTableView ? mainTableView->window() : nullptr;
                bool exported = false;
                if(mainWindow && validDuration && !fileName.isEmpty())
                {
                    QMetaObject::invokeMethod(mainWindow, "showTestConfigExportDialog", Qt::DirectConnection,
                        Q_RETURN_ARG(bool, exported), Q_ARG(QString, fileName), Q_ARG(int, visibleMilliseconds));
                }
                sendLine(QStringLiteral("ack showTestConfigExportDialog exported=%1").arg(exported ? 1 : 0));
            }
            else if(list[0] == "exportConfigTreeCsv")
            {
                const QString fileName = text.mid(QStringLiteral("exportConfigTreeCsv").size()).trimmed();
                QObject *mainWindow = mainTableView ? mainTableView->window() : nullptr;
                bool exported = false;
                if(mainWindow && !fileName.isEmpty())
                {
                    QMetaObject::invokeMethod(mainWindow, "exportConfigTreeCsv", Qt::DirectConnection,
                        Q_RETURN_ARG(bool, exported), Q_ARG(QString, fileName));
                }
                sendLine(QStringLiteral("ack exportConfigTreeCsv exported=%1").arg(exported ? 1 : 0));
            }
            else if(list[0] == "showTestLogSplitSettings")
            {
                bool validSize = false;
                bool validDuration = false;
                const double maxMB = list.size() == 3 ? list.at(1).toDouble(&validSize) : -1.0;
                const int visibleMilliseconds = list.size() == 3 ? list.at(2).toInt(&validDuration) : 0;
                QObject *mainWindow = mainTableView ? mainTableView->window() : nullptr;
                bool applied = false;
                if(mainWindow && validSize && validDuration)
                {
                    QMetaObject::invokeMethod(mainWindow, "showTestLogSplitSettings", Qt::DirectConnection,
                        Q_RETURN_ARG(bool, applied), Q_ARG(double, maxMB), Q_ARG(int, visibleMilliseconds));
                }
                sendLine(QStringLiteral("ack showTestLogSplitSettings applied=%1").arg(applied ? 1 : 0));
            }
            else if(list[0] == "setLogSplit")
            {
                bool validEnabled = false;
                bool validSize = false;
                const int enabled = list.size() == 3 ? list.at(1).toInt(&validEnabled) : 0;
                const double maxMB = list.size() == 3 ? list.at(2).toDouble(&validSize) : -1.0;
                QObject *mainWindow = mainTableView ? mainTableView->window() : nullptr;
                bool applied = false;
                if(mainWindow && validEnabled && validSize)
                {
                    QMetaObject::invokeMethod(mainWindow, "setTestLogSplit", Qt::DirectConnection,
                        Q_RETURN_ARG(bool, applied), Q_ARG(bool, enabled != 0), Q_ARG(double, maxMB));
                }
                sendLine(QStringLiteral("ack setLogSplit applied=%1").arg(applied ? 1 : 0));
            }
            else if(list[0] == "selectConfigItem")
            {
                QObject *mainWindow = mainTableView ? mainTableView->window() : nullptr;
                bool selected = false;
                if(mainWindow && list.size() >= 2 && list.size() <= 4)
                {
                    QMetaObject::invokeMethod(mainWindow, "selectTestConfigItem", Qt::DirectConnection,
                        Q_RETURN_ARG(bool, selected), Q_ARG(QString, list.at(1)),
                        Q_ARG(QString, list.size() > 2 ? list.at(2) : QString()),
                        Q_ARG(QString, list.size() > 3 ? list.at(3) : QString()));
                }
                sendLine(QStringLiteral("ack selectConfigItem selected=%1").arg(selected ? 1 : 0));
            }
            else if(list[0] == "sendControlRequest")
            {
                QObject *mainWindow = mainTableView ? mainTableView->window() : nullptr;
                bool sent = false;
                if(mainWindow && (list.size() == 2 || list.size() == 4))
                {
                    bool validLevel = true;
                    bool validTrace = true;
                    const int level = list.size() == 4 ? list.at(2).toInt(&validLevel) : 0;
                    const int trace = list.size() == 4 ? list.at(3).toInt(&validTrace) : 0;
                    if(validLevel && validTrace)
                    {
                        QMetaObject::invokeMethod(mainWindow, "sendTestControlRequest", Qt::DirectConnection,
                            Q_RETURN_ARG(bool, sent), Q_ARG(QString, list.at(1)), Q_ARG(int, level), Q_ARG(int, trace));
                    }
                }
                sendLine(QStringLiteral("ack sendControlRequest sent=%1").arg(sent ? 1 : 0));
            }
            else if(list[0] == "showTestInjectionDialog")
            {
                // showTestInjectionDialog <ms> <apid> <ctid> <serviceId> <text|binary> <data...>
                bool validDuration = false;
                const int visibleMilliseconds = list.size() >= 7 ? list.at(1).toInt(&validDuration) : 0;
                const bool binary = list.size() >= 7 && list.at(5) == QLatin1String("binary");
                QString data;
                if(list.size() >= 7)
                {
                    int offset = 0;
                    for(int skipped = 0; skipped < 6; ++skipped)
                        offset = text.indexOf(QLatin1Char(' '), offset) + 1;
                    data = text.mid(offset).trimmed();
                }
                QObject *mainWindow = mainTableView ? mainTableView->window() : nullptr;
                bool sent = false;
                if(mainWindow && validDuration)
                {
                    QMetaObject::invokeMethod(mainWindow, "showTestInjectionDialog", Qt::DirectConnection,
                        Q_RETURN_ARG(bool, sent), Q_ARG(QString, list.at(2)), Q_ARG(QString, list.at(3)),
                        Q_ARG(QString, list.at(4)), Q_ARG(QString, data), Q_ARG(bool, binary), Q_ARG(int, visibleMilliseconds));
                }
                sendLine(QStringLiteral("ack showTestInjectionDialog sent=%1").arg(sent ? 1 : 0));
            }
            else if(list[0] == "setEcuAutoReconnect")
            {
                QObject *mainWindow = mainTableView ? mainTableView->window() : nullptr;
                bool done = false;
                if(mainWindow && list.size() == 3)
                {
                    QMetaObject::invokeMethod(mainWindow, "setTestEcuAutoReconnect", Qt::DirectConnection,
                        Q_RETURN_ARG(bool, done), Q_ARG(QString, list.at(1)), Q_ARG(bool, list.at(2) != QStringLiteral("0")));
                }
                sendLine(QStringLiteral("ack setEcuAutoReconnect done=%1").arg(done ? 1 : 0));
            }
            else if(list[0] == "searchOptions")
            {
                // searchOptions <regex 0|1> <header 0|1> <payload 0|1> <caseSensitive 0|1>; applies to later search/searchAll.
                // The case option is persisted by the Viewer, so the reply returns its previous value for restoring.
                bool valid = list.size() == 5;
                int values[4] = {0, 0, 0, 0};
                for(int index = 0; valid && index < 4; ++index)
                {
                    bool ok = false;
                    values[index] = list.at(index + 1).toInt(&ok);
                    valid = ok && (values[index] == 0 || values[index] == 1);
                }
                int previousCase = -1;
                if(valid && mainTableView)
                {
                    const QList<QObject *> children = mainTableView->window()->findChildren<QObject *>();
                    for(QObject *child : children)
                    {
                        if(QString::fromLatin1(child->metaObject()->className()) == QStringLiteral("CSearchDialog"))
                        {
                            if(QObject *option = child->findChild<QObject *>(QStringLiteral("checkBoxCaseSensitive")))
                                previousCase = option->property("checked").toBool() ? 1 : 0;
                            break;
                        }
                    }
                    s_searchRegExp = values[0] != 0;
                    s_searchHeader = values[1] != 0;
                    s_searchPayload = values[2] != 0;
                    s_searchCase = values[3];
                }
                if(valid)
                    sendLine(QStringLiteral("ack searchOptions previousCase=%1").arg(previousCase));
                else
                    sendLine(QStringLiteral("error searchOptions invalid"));
            }
            else if(list[0] == "getFilterState" || list[0] == "setFiltersEnabled" || list[0] == "setFilterChecked" || list[0] == "saveFilters" || list[0] == "applyViewerFilters")
            {
                QObject *mainWindow = mainTableView ? mainTableView->window() : nullptr;
                if(!mainWindow)
                {
                    sendLine(QStringLiteral("error %1 no-window").arg(list[0]));
                }
                else if(list[0] == "getFilterState")
                {
                    QString state;
                    QMetaObject::invokeMethod(mainWindow, "testFilterState", Qt::DirectConnection, Q_RETURN_ARG(QString, state));
                    sendLine(QStringLiteral("filterState %1").arg(state));
                }
                else if(list[0] == "setFiltersEnabled")
                {
                    bool done = false;
                    const bool valid = list.size() == 2 && (list.at(1) == QStringLiteral("0") || list.at(1) == QStringLiteral("1"));
                    if(valid)
                        QMetaObject::invokeMethod(mainWindow, "setTestFiltersEnabled", Qt::DirectConnection,
                            Q_RETURN_ARG(bool, done), Q_ARG(bool, list.at(1) == QStringLiteral("1")));
                    sendLine(valid ? QStringLiteral("ack setFiltersEnabled done=%1").arg(done ? 1 : 0)
                                   : QStringLiteral("error setFiltersEnabled invalid"));
                }
                else if(list[0] == "setFilterChecked")
                {
                    // setFilterChecked <index> <0|1>: tick or untick one filter of the list and press Apply.
                    bool ok = false, done = false;
                    const int index = list.size() == 3 ? list.at(1).toInt(&ok) : -1;
                    const bool valid = ok && (list.at(2) == QStringLiteral("0") || list.at(2) == QStringLiteral("1"));
                    if(valid)
                    {
                        QMetaObject::invokeMethod(mainWindow, "setTestFilterChecked", Qt::DirectConnection,
                            Q_RETURN_ARG(bool, done), Q_ARG(int, index), Q_ARG(bool, list.at(2) == QStringLiteral("1")));
                        if(done)
                            QMetaObject::invokeMethod(mainWindow, "on_applyConfig_clicked", Qt::QueuedConnection);
                    }
                    sendLine(valid ? QStringLiteral("ack setFilterChecked done=%1").arg(done ? 1 : 0)
                                   : QStringLiteral("error setFilterChecked invalid"));
                }
                else if(list[0] == "saveFilters")
                {
                    const QString fileName = text.mid(QStringLiteral("saveFilters").size()).trimmed();
                    bool saved = false;
                    QMetaObject::invokeMethod(mainWindow, "saveTestFilters", Qt::DirectConnection,
                        Q_RETURN_ARG(bool, saved), Q_ARG(QString, fileName));
                    sendLine(QStringLiteral("ack saveFilters saved=%1").arg(saved ? 1 : 0));
                }
                else
                {
                    // Same as pressing the Apply button after loading or editing filters.
                    const bool applied = QMetaObject::invokeMethod(mainWindow, "on_applyConfig_clicked", Qt::QueuedConnection);
                    sendLine(QStringLiteral("ack applyViewerFilters applied=%1").arg(applied ? 1 : 0));
                }
            }
            else if(list[0] == "getConfigItemState")
            {
                QObject *mainWindow = mainTableView ? mainTableView->window() : nullptr;
                QString state;
                if(mainWindow && list.size() >= 2 && list.size() <= 4)
                {
                    QMetaObject::invokeMethod(mainWindow, "testConfigItemState", Qt::DirectConnection,
                        Q_RETURN_ARG(QString, state), Q_ARG(QString, list.at(1)),
                        Q_ARG(QString, list.size() > 2 ? list.at(2) : QString()),
                        Q_ARG(QString, list.size() > 3 ? list.at(3) : QString()));
                }
                if(state.isEmpty())
                    sendLine(QStringLiteral("configItem found=0"));
                else
                    sendLine(QStringLiteral("configItem found=1 %1").arg(state));
            }
            else if(list[0] == "showTestSaveAsDialog")
            {
                const QString rest = text.mid(QStringLiteral("showTestSaveAsDialog").size()).trimmed();
                const int split = rest.indexOf(QLatin1Char(' '));
                bool validDuration = false;
                const int visibleMilliseconds = split > 0 ? rest.left(split).toInt(&validDuration) : 0;
                const QString fileName = split > 0 ? rest.mid(split + 1).trimmed() : QString();
                QObject *mainWindow = mainTableView ? mainTableView->window() : nullptr;
                bool saved = false;
                if(mainWindow && validDuration && !fileName.isEmpty())
                {
                    QMetaObject::invokeMethod(mainWindow, "showTestSaveAsDialog", Qt::DirectConnection,
                        Q_RETURN_ARG(bool, saved), Q_ARG(QString, fileName), Q_ARG(int, visibleMilliseconds));
                }
                sendLine(QStringLiteral("ack showTestSaveAsDialog saved=%1").arg(saved ? 1 : 0));
            }
            else if(list[0] == "getLogFileState")
            {
                QObject *mainWindow = mainTableView ? mainTableView->window() : nullptr;
                QString state;
                if(mainWindow)
                {
                    QMetaObject::invokeMethod(mainWindow, "testLogFileState", Qt::DirectConnection,
                        Q_RETURN_ARG(QString, state));
                }
                if(state.isEmpty())
                    sendLine(QStringLiteral("error getLogFileState unavailable"));
                else
                    sendLine(QStringLiteral("logFile %1").arg(state));
            }
            else if(list[0] == "getAutoMark" || list[0] == "setAutoMark" || list[0] == "showTestAutoMarkSettings")
            {
                QObject *mainWindow = mainTableView ? mainTableView->window() : nullptr;
                auto flag = [&list](int index) { return list.at(index) == QStringLiteral("1"); };
                auto isFlag = [&list](int index) { return list.at(index) == QStringLiteral("0") || list.at(index) == QStringLiteral("1"); };
                if(!mainWindow)
                {
                    sendLine(QStringLiteral("error %1 no-window").arg(list[0]));
                }
                else if(list[0] == "getAutoMark")
                {
                    QString state;
                    QMetaObject::invokeMethod(mainWindow, "testAutoMarkState", Qt::DirectConnection, Q_RETURN_ARG(QString, state));
                    sendLine(QStringLiteral("autoMark %1").arg(state));
                }
                else if(list[0] == "setAutoMark")
                {
                    bool done = false;
                    const bool valid = list.size() == 4 && isFlag(1) && isFlag(2) && isFlag(3);
                    if(valid)
                        QMetaObject::invokeMethod(mainWindow, "setTestAutoMark", Qt::DirectConnection, Q_RETURN_ARG(bool, done),
                            Q_ARG(bool, flag(1)), Q_ARG(bool, flag(2)), Q_ARG(bool, flag(3)));
                    sendLine(valid ? QStringLiteral("ack setAutoMark done=%1").arg(done ? 1 : 0)
                                   : QStringLiteral("error setAutoMark invalid"));
                }
                else
                {
                    bool done = false;
                    bool validDuration = false;
                    const int visibleMilliseconds = list.size() == 5 ? list.at(4).toInt(&validDuration) : 0;
                    const bool valid = list.size() == 5 && isFlag(1) && isFlag(2) && isFlag(3) && validDuration;
                    if(valid)
                        QMetaObject::invokeMethod(mainWindow, "showTestAutoMarkSettings", Qt::DirectConnection, Q_RETURN_ARG(bool, done),
                            Q_ARG(bool, flag(1)), Q_ARG(bool, flag(2)), Q_ARG(bool, flag(3)), Q_ARG(int, visibleMilliseconds));
                    sendLine(valid ? QStringLiteral("ack showTestAutoMarkSettings done=%1").arg(done ? 1 : 0)
                                   : QStringLiteral("error showTestAutoMarkSettings invalid"));
                }
            }
            else if(list[0] == "getTableRowColor")
            {
                bool validRow = false;
                const int row = list.size() == 2 ? list.at(1).toInt(&validRow) : -1;
                const QAbstractItemModel *model = mainTableView ? mainTableView->model() : nullptr;
                if(model && validRow && row >= 0 && row < model->rowCount())
                {
                    const QColor color = model->data(model->index(row, FieldNames::Payload), Qt::BackgroundRole).value<QBrush>().color();
                    sendLine(QStringLiteral("tableRowColor row=%1 color=%2 subtype=%3")
                                 .arg(row).arg(color.name(),
                                               model->data(model->index(row, FieldNames::Subtype), Qt::DisplayRole).toString().simplified()));
                }
                else
                {
                    sendLine(QStringLiteral("error getTableRowColor invalid"));
                }
            }
            else if(list[0] == "getTableRow")
            {
                bool validRow = false;
                const int row = list.size() == 2 ? list.at(1).toInt(&validRow) : -1;
                const QAbstractItemModel *model = mainTableView ? mainTableView->model() : nullptr;
                if(model && validRow && row >= 0 && row < model->rowCount())
                {
                    auto cell = [model, row](FieldNames::Fields field) {
                        return model->data(model->index(row, field), Qt::DisplayRole).toString().simplified();
                    };
                    // The payload is the last field because it may contain spaces.
                    sendLine(QStringLiteral("tableRow row=%1 ecu=%2 apid=%3 ctid=%4 type=%5 subtype=%6 mode=%7 args=%8 payload=%9")
                                 .arg(row).arg(cell(FieldNames::EcuId), cell(FieldNames::AppId), cell(FieldNames::ContextId),
                                              cell(FieldNames::Type), cell(FieldNames::Subtype), cell(FieldNames::Mode),
                                              cell(FieldNames::ArgCount), cell(FieldNames::Payload)));
                }
                else
                {
                    sendLine(QStringLiteral("error getTableRow invalid"));
                }
            }
            else if(list[0] == "getConfigTreeState")
            {
                QTreeWidget *configTree = mainTableView
                    ? mainTableView->window()->findChild<QTreeWidget *>(QStringLiteral("configWidget"))
                    : nullptr;
                int ecuCount = 0;
                int applicationCount = 0;
                int contextCount = 0;
                QString selectedEcu;
                if(configTree)
                {
                    ecuCount = configTree->topLevelItemCount();
                    const QList<QTreeWidgetItem *> selectedItems = configTree->selectedItems();
                    if(selectedItems.count() == 1)
                        selectedEcu = selectedItems.constFirst()->text(0);
                    for(int ecuRow = 0; ecuRow < ecuCount; ++ecuRow)
                    {
                        QTreeWidgetItem *ecu = configTree->topLevelItem(ecuRow);
                        if(!ecu)
                            continue;
                        applicationCount += ecu->childCount();
                        for(int appRow = 0; appRow < ecu->childCount(); ++appRow)
                        {
                            QTreeWidgetItem *app = ecu->child(appRow);
                            if(app)
                                contextCount += app->childCount();
                        }
                    }
                }
                sendLine(QStringLiteral("configTree ecus=%1 apps=%2 contexts=%3 selected=%4")
                             .arg(ecuCount).arg(applicationCount).arg(contextCount).arg(selectedEcu));
            }
            else if(list[0] == "search" || list[0] == "searchAll")
            {
                const bool findAll = list[0] == QStringLiteral("searchAll");
                const QString searchText = text.mid(list[0].size()).trimmed();
                lastSearchRow = -1;

                if(mainTableView && mainTableView->model() && mainTableView->selectionModel() && !searchText.isEmpty())
                {
                    // Keep the real, visible toolbar in sync with the search action so
                    // a person following the feature show can see the searched text.
                    if(QToolBar *searchToolbar = mainTableView->window()->findChild<QToolBar *>(QStringLiteral("searchToolbar")))
                        searchToolbar->setVisible(true);
                    const QList<QLineEdit *> lineEdits = mainTableView->window()->findChildren<QLineEdit *>();
                    for(QLineEdit *lineEdit : lineEdits)
                    {
                        bool belongsToSearchForm = false;
                        for(QObject *parent = lineEdit ? lineEdit->parent() : nullptr; parent; parent = parent->parent())
                        {
                            if(QString::fromLatin1(parent->metaObject()->className()) == QStringLiteral("SearchForm"))
                            {
                                belongsToSearchForm = true;
                                break;
                            }
                        }
                        if(belongsToSearchForm)
                        {
                            lineEdit->setText(searchText);
                            lineEdit->setFocus(Qt::OtherFocusReason);
                            lineEdit->selectAll();
                            break;
                        }
                    }
                    QObject *searchDialog = nullptr;
                    const QList<QObject *> children = mainTableView->window()->findChildren<QObject *>();
                    for(QObject *child : children)
                    {
                        if(QString::fromLatin1(child->metaObject()->className()) == QStringLiteral("CSearchDialog"))
                        {
                            searchDialog = child;
                            break;
                        }
                    }
                    if(searchDialog)
                    {
                        // Exercise the product search dialog rather than duplicating its matching logic.
                        // Configure the actual dialog for deterministic, single-step plain-text payload search.
                        const auto setSearchOption = [searchDialog](const char *name, bool value) {
                            if(QObject *option = searchDialog->findChild<QObject *>(QString::fromLatin1(name)))
                                QMetaObject::invokeMethod(option, "setChecked", Qt::DirectConnection, Q_ARG(bool, value));
                        };
                        setSearchOption("checkBoxFindAll", findAll);
                        setSearchOption("checkBoxRegExp", s_searchRegExp);
                        setSearchOption("checkBoxHeader", s_searchHeader);
                        setSearchOption("checkBoxPayload", s_searchPayload);
                        if(s_searchCase >= 0)
                            setSearchOption("checkBoxCaseSensitive", s_searchCase != 0);
                        QObject *searchTextInput = searchDialog->findChild<QObject *>(QStringLiteral("lineEditSearch"));
                        const bool textSet = searchTextInput && QMetaObject::invokeMethod(searchTextInput, "setText",
                                                                                            Qt::DirectConnection, Q_ARG(QString, searchText));
                        const bool searchStarted = QMetaObject::invokeMethod(searchDialog, "findNextClicked",
                                                                              Qt::DirectConnection);
                        if(textSet && searchStarted)
                        {
                            // Match the normal toolbar action: it shows the populated
                            // Search Results dock at the bottom of the Viewer window.
                            QMetaObject::invokeMethod(mainTableView->window(), "on_actionFindNext", Qt::DirectConnection);
                            if(!findAll)
                            {
                                QAbstractItemModel *model = mainTableView->model();
                                // SearchDialog clears selection and records the visible highlight in CTableModel.
                                // Read that product state through its Qt meta-object test seam.
                                QMetaObject::invokeMethod(model, "searchHitRow", Qt::DirectConnection,
                                                          Q_RETURN_ARG(int, lastSearchRow));
                            }
                        }
                    }
                }
                sendLine(findAll ? QStringLiteral("ack searchAll started=1") :
                                   QStringLiteral("ack search row=%1").arg(lastSearchRow));
            }
            else if(list[0] == "markerSelected")
            {
                const bool marked = mainTableView && mainTableView->selectionModel() &&
                    mainTableView->selectionModel()->hasSelection() &&
                    QMetaObject::invokeMethod(mainTableView->window(), "mark_unmark_lines", Qt::DirectConnection);
                sendLine(QStringLiteral("ack markerSelected marked=%1").arg(marked ? 1 : 0));
            }
            else if(list[0] == "clearTableSelection")
            {
                const bool cleared = mainTableView && mainTableView->selectionModel();
                if(cleared)
                    // clearSelection() deliberately keeps the current index. That
                    // leaves a focused-current-row highlight over the manual marker;
                    // clear() removes both, exposing the configured marker colour.
                    mainTableView->selectionModel()->clear();
                sendLine(QStringLiteral("ack clearTableSelection cleared=%1").arg(cleared ? 1 : 0));
            }
            else if(list[0] == "showMarkerContextMenu")
            {
                bool shown = false;
                if(mainTableView && mainTableView->model() && mainTableView->selectionModel())
                {
                    const QModelIndex current = mainTableView->selectionModel()->currentIndex();
                    const QPoint position = current.isValid() ? mainTableView->visualRect(current).center()
                                                              : mainTableView->viewport()->rect().center();
                    // The product slot uses QMenu::exec(). Close that real menu after a
                    // short observation interval so the following command can use its
                    // actual Mark/Unmark action.
                    QTimer::singleShot(3000, [] {
                        if(QWidget *popup = QApplication::activePopupWidget()) popup->close();
                    });
                    shown = QMetaObject::invokeMethod(mainTableView->window(),
                        "on_tableView_customContextMenuRequested", Qt::DirectConnection, Q_ARG(QPoint, position));
                }
                sendLine(QStringLiteral("ack showMarkerContextMenu shown=%1").arg(shown ? 1 : 0));
            }
            else if(list[0] == "showManualMarkerColorSetting")
            {
                bool shown = false;
                if(mainTableView)
                {
                    // This is the actual Settings dialog used by the product. Once its
                    // modal event loop is running, select the tab that contains the
                    // "Manual marker color" preview and dismiss it after observation.
                    QTimer::singleShot(0, [] {
                        QDialog *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                        if(!dialog)
                            return;
                        if(QTabWidget *tabs = dialog->findChild<QTabWidget *>())
                        {
                            for(int index = 0; index < tabs->count(); ++index)
                            {
                                if(tabs->tabText(index) == QStringLiteral("Project Other"))
                                {
                                    tabs->setCurrentIndex(index);
                                    break;
                                }
                            }
                        }
                    });
                    QTimer::singleShot(3500, [] {
                        if(QDialog *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
                            dialog->reject();
                    });
                    shown = QMetaObject::invokeMethod(mainTableView->window(),
                        "on_action_menuFile_Settings_triggered", Qt::DirectConnection);
                }
                sendLine(QStringLiteral("ack showManualMarkerColorSetting shown=%1").arg(shown ? 1 : 0));
            }
            else if(list[0] == "clearMarkers")
            {
                const bool cleared = mainTableView &&
                    QMetaObject::invokeMethod(mainTableView->window(), "unmark_all_lines", Qt::DirectConnection);
                sendLine(QStringLiteral("ack clearMarkers cleared=%1").arg(cleared ? 1 : 0));
            }
            else if(list[0] == "showFilterDialog")
            {
                if(mainTableView)
                {
                    QObject *filterPage = mainTableView->window()->findChild<QObject *>(QStringLiteral("tabPFilter"));
                    if(filterPage)
                    {
                        QWidget *filterWidget = qobject_cast<QWidget *>(filterPage);
                        for(QObject *parent = filterPage->parent(); parent; parent = parent->parent())
                        {
                            if(QTabWidget *tabs = qobject_cast<QTabWidget *>(parent))
                            {
                                tabs->setCurrentWidget(filterWidget);
                                break;
                            }
                        }
                    }
                }
                const bool shown = mainTableView && QMetaObject::invokeMethod(mainTableView->window(),
                    "on_action_menuFilter_Add_triggered", Qt::QueuedConnection);
                sendLine(QStringLiteral("ack showFilterDialog shown=%1").arg(shown ? 1 : 0));
            }
            else if(list[0] == "preparePayloadFilter" || list[0] == "applyPayloadFilter")
            {
                const QString type = list.size() > 1 ? list.at(1) : QString();
                const QString commandName = list.at(0);
                const QString payload = text.mid(commandName.size()).trimmed().section(' ', 1);
                QDialog *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                const bool isMarker = type.startsWith(QStringLiteral("marker")) || type == QStringLiteral("marker");
                const QString filterType = isMarker ? QStringLiteral("marker") : type;
                const bool validType = filterType == QStringLiteral("positive") || filterType == QStringLiteral("negative") || filterType == QStringLiteral("marker");
                if(dialog && validType && !payload.isEmpty())
                {
                    const auto setText = [dialog](const QString &name, const QString &value) {
                        if(QObject *widget = dialog->findChild<QObject *>(name))
                            QMetaObject::invokeMethod(widget, "setText", Qt::DirectConnection, Q_ARG(QString, value));
                    };
                    const auto setChecked = [dialog](const QString &name, bool value) {
                        if(QObject *widget = dialog->findChild<QObject *>(name))
                            QMetaObject::invokeMethod(widget, "setChecked", Qt::DirectConnection, Q_ARG(bool, value));
                    };
                    const QString typeButton = filterType == QStringLiteral("positive") ? QStringLiteral("pushButton_Positive") :
                                               filterType == QStringLiteral("negative") ? QStringLiteral("pushButton_Negative") :
                                                                                     QStringLiteral("pushButton_Marker");
                    // The dialog checks Positive first when reading its type. Explicitly
                    // clear all three buttons before clicking the requested one; depending
                    // on the active Qt style, a programmatic click alone does not reliably
                    // clear the initially selected Positive button.
                    for(const QString &buttonName : {QStringLiteral("pushButton_Positive"),
                                                     QStringLiteral("pushButton_Negative"),
                                                     QStringLiteral("pushButton_Marker")})
                    {
                        if(QObject *button = dialog->findChild<QObject *>(buttonName))
                            QMetaObject::invokeMethod(button, "setChecked", Qt::DirectConnection, Q_ARG(bool, false));
                    }
                    if(QObject *button = dialog->findChild<QObject *>(typeButton))
                        QMetaObject::invokeMethod(button, "click", Qt::DirectConnection);

                    QString colourButton = QStringLiteral("pushButton_c8");
                    QString colorName = QStringLiteral("green");
                    if(type == QStringLiteral("markerBlue") || type == QStringLiteral("blue")) {
                        colourButton = QStringLiteral("pushButton_c9");
                        colorName = QStringLiteral("blue");
                    } else if(type == QStringLiteral("markerViolet") || type == QStringLiteral("markerPurple") || type == QStringLiteral("violet") || type == QStringLiteral("purple")) {
                        colourButton = QStringLiteral("pushButton_c10");
                        colorName = QStringLiteral("violet");
                    } else if(type == QStringLiteral("markerGreen") || type == QStringLiteral("green") || filterType == QStringLiteral("positive")) {
                        colourButton = QStringLiteral("pushButton_c8");
                        colorName = QStringLiteral("green");
                    } else if(type == QStringLiteral("markerYellow") || type == QStringLiteral("yellow")) {
                        colourButton = QStringLiteral("pushButton_c7");
                        colorName = QStringLiteral("yellow");
                    } else {
                        colourButton = QStringLiteral("pushButton_c0");
                        colorName = QStringLiteral("red");
                    }

                    setText(QStringLiteral("lineEditName"), QStringLiteral("%1: %2 (%3)")
                        .arg(filterType.toUpper(), payload, colorName));
                    setChecked(QStringLiteral("checkBoxActive"), true);
                    setChecked(QStringLiteral("checkBoxPayloadText"), true);
                    if(QObject *button = dialog->findChild<QObject *>(colourButton))
                        QMetaObject::invokeMethod(button, "click", Qt::DirectConnection);
                    setText(QStringLiteral("lineEditPayloadText"), payload);
                    if(commandName == QStringLiteral("applyPayloadFilter"))
                    {
                        dialog->accept();
                        // The original Filter Add slot is still unwinding from its modal dlg.exec().
                        // Queue applying configuration until after it has added the FilterItem to the Viewer tree.
                        QMetaObject::invokeMethod(mainTableView->window(), "on_applyConfig_clicked", Qt::QueuedConnection);
                        sendLine(QStringLiteral("ack applyPayloadFilter type=%1 payload=%2").arg(type, payload));
                    }
                    else
                    {
                        sendLine(QStringLiteral("ack preparePayloadFilter type=%1 payload=%2").arg(type, payload));
                    }
                }
                else
                {
                    sendLine(QStringLiteral("error %1 dialog=%2 type=%3").arg(commandName).arg(dialog ? 1 : 0).arg(type));
                }
            }
            else if(list[0] == "acceptPayloadFilter")
            {
                QDialog *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                if(dialog)
                {
                    dialog->accept();
                    QMetaObject::invokeMethod(mainTableView->window(), "on_applyConfig_clicked", Qt::QueuedConnection);
                    sendLine(QStringLiteral("ack acceptPayloadFilter accepted=1"));
                }
                else
                {
                    sendLine(QStringLiteral("error acceptPayloadFilter dialog=0"));
                }
            }
            else if(list[0] == "clearViewerFilters")
            {
                const bool cleared = mainTableView && QMetaObject::invokeMethod(mainTableView->window(),
                    "on_action_menuFilter_Clear_all_triggered", Qt::DirectConnection);
                if(cleared)
                    QMetaObject::invokeMethod(mainTableView->window(), "on_applyConfig_clicked", Qt::QueuedConnection);
                sendLine(QStringLiteral("ack clearViewerFilters cleared=%1").arg(cleared ? 1 : 0));
            }
            else if(list[0]=="injection")
            {
                QString ecuId = list[1];
                for(int num=0;num<ecuList.length();num++)
                {
                    if(ecuList.at(num).contains(ecuId) && dltControl)
                    {
                        list.removeAt(0);
                        list.removeAt(0);
                        dltControl->sendInjection(num,"DLT","Test",4096,list.join(' ').toLatin1());
                        qDebug() << "DltTestRobot: send injection" << list.join(' ');
                    }
                }

            }
            else if(list[0]=="filter")
            {
                if(list[1]=="clear")
                {
                    filterEcuId.clear();
                    filterAppId.clear();
                    filterCtxId.clear();
                }
                else if(list[1]=="add")
                {
                    filterEcuId.append(list[2]);
                    filterAppId.append(list[3]);
                    filterCtxId.append(list[4]);
                }

            }
            else if(list[0]=="newFile")
            {
                list.removeAt(0);
                if(dltControl && !list.isEmpty())
                    dltControl->newFile(list.join(' ').toLatin1());
            }
            else if(list[0]=="openFile")
            {
                list.removeAt(0);
                if(dltControl && !list.isEmpty())
                    dltControl->openFile(QStringList(list.join(' ').toLatin1()));
            }
            else if(list[0]=="saveAsFile")
            {
                list.removeAt(0);
                if(dltControl && !list.isEmpty())
                    dltControl->saveAsFile(list.join(' ').toLatin1());
            }
            else if(list[0]=="reopenFile")
            {
                if(dltControl)
                    dltControl->reopenFile();
            }
            else if(list[0]=="clearFile")
            {
                if(dltControl)
                    dltControl->clearFile();
                sendLine(QStringLiteral("ack clearFile cleared=%1").arg(dltControl ? 1 : 0));
            }
            else if(list[0]=="quitDltViewer")
            {
                if(dltControl)
                    dltControl->quitDltViewer();
            }
            else if(list[0]=="marker")
            {
                if(dltControl)
                    dltControl->marker();
            }
            else if(list[0]=="connectAllEcu")
            {
                if(dltControl)
                    dltControl->connectAllEcu();
            }
            else if(list[0]=="disconnectAllEcu")
            {
                if(dltControl)
                    dltControl->disconnectAllEcu();
            }
        }
    }
}

void DltTestRobotPlugin::sendLine(const QString &text)
{
    if(tcpSocket)
    {
        tcpSocket->write(text.toUtf8());
        tcpSocket->write("\n");
        tcpSocket->flush();
    }
}

void DltTestRobotPlugin::newConnection()
{
    tcpSocket = tcpServer.nextPendingConnection();
    connect(tcpSocket, SIGNAL(connected()), this, SLOT(connected()));
    connect(tcpSocket, SIGNAL(disconnected()), this, SLOT(disconnected()));
    connect(tcpSocket, SIGNAL(readyRead()), this, SLOT(readyRead()));
    tcpServer.pauseAccepting();

    //readData.clear();
    qDebug() << "DltTestRobot: connected";

    form->status("connected");

}

void DltTestRobotPlugin::connected()
{
}

void DltTestRobotPlugin::disconnected()
{
    tcpSocket->close();
    disconnect(tcpSocket, SIGNAL(connected()), this, SLOT(connected()));
    disconnect(tcpSocket, SIGNAL(disconnected()), this, SLOT(disconnected()));
    disconnect(tcpSocket, SIGNAL(readyRead()), this, SLOT(readyRead()));
    //delete tcpSocket;
    tcpSocket = 0;
    tcpServer.resumeAccepting();

    qDebug() << "DltTestRobot: disconnected";

    form->status("listening");

}

unsigned int DltTestRobotPlugin::getPort() const
{
    return port;
}

void DltTestRobotPlugin::setPort(unsigned int value)
{
    port = value;
}

void DltTestRobotPlugin::start()
{
    if(tcpServer.isListening())
        return ;

    tcpServer.setMaxPendingConnections(1);

    // The robot can open files, change filters and write files, so it listens on localhost only.
    // Set DLT_VIEWER_TEST_ROBOT_LISTEN=any (or an IP address) to accept remote clients, as earlier versions did.
    QHostAddress listenAddress(QHostAddress::LocalHost);
    const QString requestedAddress = qEnvironmentVariable("DLT_VIEWER_TEST_ROBOT_LISTEN").trimmed();
    if(requestedAddress.compare(QStringLiteral("any"), Qt::CaseInsensitive) == 0)
    {
        listenAddress = QHostAddress(QHostAddress::Any);
    }
    else if(!requestedAddress.isEmpty() && !listenAddress.setAddress(requestedAddress))
    {
        qDebug() << "DltTestRobot: invalid DLT_VIEWER_TEST_ROBOT_LISTEN" << requestedAddress << ", using localhost";
        listenAddress = QHostAddress(QHostAddress::LocalHost);
    }

    if(tcpServer.listen(listenAddress,port)==true)
    {
        connect(&tcpServer, SIGNAL(newConnection()), this, SLOT(newConnection()));

        form->status("listening");

        qDebug() << "DltTestRobot: listening" << listenAddress.toString() << port;
    }
    else
    {

        form->status("error");

        qDebug() << "DltTestRobot: error" << port;
    }

    form->start();
}

void DltTestRobotPlugin::stop()
{
    if(tcpSocket && tcpSocket->isOpen())
    {
        disconnect(tcpSocket, SIGNAL(connected()), this, SLOT(connected()));
        disconnect(tcpSocket, SIGNAL(disconnected()), this, SLOT(disconnected()));
        tcpSocket->close();
    }

    disconnect(&tcpServer, SIGNAL(newConnection()), this, SLOT(newConnection()));
    tcpServer.close();

    form->status("stopped");
    qDebug() << "DltTestRobot: stopped";

    form->stop();
}


#if QT_VERSION < QT_VERSION_CHECK(5, 0, 0)
Q_EXPORT_PLUGIN2(dlttestrobotplugin, DltTestRobotPlugin);
#endif

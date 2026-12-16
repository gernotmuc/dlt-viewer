# DLT Test Robot plugin

Small TCP remote control for the DLT Viewer GUI. It is meant for automated GUI tests, scripted demos and
reproducing bugs. The plugin does nothing unless it is loaded and enabled.

## Enabling

- In the Viewer: load the plugin, set it to *Enable* (plugin settings), the server starts with the Viewer.
- For a single run without touching the settings: set the environment variable `DLT_VIEWER_TEST_ROBOT` (any value)
  before starting the Viewer.
- Optional: `DLT_VIEWER_TEST_NO_DEFAULT_FILTERS` (any value) skips loading the default filters.

## Connection

- Default port `4490` (configurable in the plugin dialog).
- The server listens on `127.0.0.1` only. Set `DLT_VIEWER_TEST_ROBOT_LISTEN=any` (or a specific IP address) before
  starting the Viewer to accept remote clients. Anybody who can connect can open files, change filters and write
  files with the rights of the Viewer, so only do that in a trusted network.
- One client at a time, protocol is plain text, one command per line (`\n`), arguments separated by blanks.
- Many commands answer with one line: `ack <command> key=value ...`, a state line, or `error <command> ...`.
  The first group below does not answer.

## Commands

Commands marked with (hook) use the `Q_INVOKABLE` test helpers in `src/mainwindow_testhooks.cpp`.

### File and ECU control (no answer except `clearFile`)

| Command | Description |
| --- | --- |
| `newFile <path>` / `openFile <path>` / `saveAsFile <path>` | create, open or save the current log file |
| `reopenFile`, `clearFile`, `quitDltViewer` | reopen, clear, quit |
| `connectAllEcu`, `disconnectAllEcu` | connect or disconnect all configured ECUs |
| `marker` | toggle marker of the selected lines |
| `injection <ecu> <data...>` | send an injection message to the ECU |
| `filter clear` / `filter add <ecu> <apid> <ctid>` | messages matching an added entry are sent to the client as `<ecu> <apid> <ctid> <payload>` |

### Table and search

| Command | Description |
| --- | --- |
| `getState` | `state tableRows= selectedRow= searchRow= searchRows=` |
| `getTableRow <row>`, `getTableRowColor <row>` | cell contents / background colour of a row |
| `selectRow <row>`, `scrollToRow <row>`, `clearTableSelection` | selection and scrolling |
| `openSupportedFile <path>`, `chooseSupportedFile <path>` | open a .dlt/.pcap/.mf4 file; `chooseSupportedFile` first shows the open dialog with the file selected for 3.5 s |
| `searchOptions <regex> <header> <payload> <case>` | options (0/1) for the following searches, returns the previous case option |
| `search <text>`, `searchAll <text>` | find next / find all in the search dialog |
| `markerSelected`, `clearMarkers`, `showMarkerContextMenu`, `showManualMarkerColorSetting` | manual markers |

### Filters

| Command | Description |
| --- | --- |
| `showFilterDialog` | open the add-filter dialog |
| `preparePayloadFilter <positive\|negative\|marker[Color]> <text>` | fill the open filter dialog |
| `applyPayloadFilter <type> <text>`, `acceptPayloadFilter` | fill and accept the dialog, then apply the configuration |
| `getFilterState`, `setFiltersEnabled <0\|1>`, `setFilterChecked <index> <0\|1>` (hook) | inspect and change the filter list |
| `saveFilters <path>` (hook), `applyViewerFilters`, `clearViewerFilters` | save, apply, clear |
| `getAutoMark`, `setAutoMark <fatal> <warn> <marker>`, `showTestAutoMarkSettings <fatal> <warn> <marker> <ms>` (hook) | automatic marking of fatal/warning/marker messages |

### ECU configuration, control requests and logging (hook)

| Command | Description |
| --- | --- |
| `setupTestUdp <port>`, `setupTestTcp <port>` | add and connect a localhost ECU |
| `showTestLiveConfig`, `enableTestLiveAutoscroll`, `getConfigTreeState` | configuration tab and tree summary |
| `selectConfigItem <ecu> [apid [ctid]]`, `getConfigItemState <ecu> [apid [ctid]]` | select / inspect a tree item |
| `sendControlRequest <kind> [<logLevel> <traceStatus>]` | send a control request for the selected item |
| `showTestSelectedEcuSettings <ms>`, `showTestInjectionDialog <ms> <apid> <ctid> <serviceId> <text\|binary> <data...>` | show dialogs for a given time |
| `setEcuAutoReconnect <ecu> <0\|1>` | auto reconnect |
| `showTestConfigExportMenu <ms>`, `showTestConfigExportDialog <ms> <path>`, `exportConfigTreeCsv <path>` | export of IDs as CSV |
| `showTestLogSplitSettings <maxMB> <ms>`, `setLogSplit <0\|1> <maxMB>`, `getLogFileState`, `showTestSaveAsDialog <ms> <path>` | log file split and save-as |

## Notes for maintainers

- The plugin reaches the Viewer through the Qt meta-object system (`QMetaObject::invokeMethod` and `findChild`),
  so it needs no extra interface in the plugin API.
- New hooks belong into `src/mainwindow_testhooks.cpp`, not into `mainwindow.cpp`.
- If a hook is missing (older Viewer), the command answers with `...=0` or an error instead of crashing.

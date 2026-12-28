// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick 2.6
import Sailfish.Silica 1.0
import harbour.podcatcher 1.0

Dialog {
    id: dialog
    property Item returnPage
    readonly property bool finished: opmlManager.importTotal > 0 && !opmlManager.importRunning
    allowedOrientations: Orientation.All
    canAccept: finished
    backNavigation: finished
    acceptDestination: returnPage
    acceptDestinationAction: PageStackAction.Pop
    onAccepted: opmlManager.clear()

    Column {
        id: summary
        anchors.bottom: parent.bottom
        width: parent.width
        Separator {
            width: parent.width
            color: Theme.secondaryColor
        }
        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            topPadding: Theme.paddingSmall
            bottomPadding: Theme.paddingMedium
            color: Theme.highlightColor
            text: dialog.finished
                  ? qsTr("Imported: %1 · Skipped: %2 · Failed: %3")
                    .arg(opmlManager.importSuccessful).arg(opmlManager.importSkipped).arg(opmlManager.importFailed)
                  : qsTr("Completed: %1 of %2").arg(opmlManager.importProcessed).arg(opmlManager.importTotal)
        }
    }

    SilicaListView {
        id: list
        anchors.top: parent.top
        anchors.bottom: summary.top
        width: parent.width
        clip: true
        spacing: 1
        model: opmlImportRows
        header: DialogHeader {
            width: list.width
            acceptText: qsTr("Done")
            cancelText: dialog.finished ? qsTr("Back") : ""
        }
        delegate: Item {
            width: list.width
            height: Math.max(cover.height, details.height)
            OpmlPodcastCover {
                id: cover
                sourceUrl: model.logoUrl
                loading: model.logoLoading
            }
            Column {
                id: details
                anchors.left: cover.right
                anchors.leftMargin: Theme.paddingMedium
                anchors.right: parent.right
                anchors.rightMargin: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                readonly property color statusColor: {
                    switch (model.importState) {
                    case OpmlManager.Imported: return Theme.primaryColor
                    case OpmlManager.Importing: return Theme.highlightColor
                    case OpmlManager.Failed: return Theme.errorColor
                    default: return Theme.secondaryColor
                    }
                }
                Label {
                    width: parent.width
                    textFormat: Text.PlainText
                    text: model.title
                    color: parent.statusColor
                    wrapMode: Text.Wrap
                }
                Label {
                    width: parent.width
                    textFormat: Text.PlainText
                    color: parent.statusColor
                    font.pixelSize: Theme.fontSizeSmall
                    wrapMode: Text.Wrap
                    text: {
                        switch (model.importState) {
                        case OpmlManager.Imported: return qsTr("Imported")
                        case OpmlManager.Importing: return qsTr("Importing…")
                        case OpmlManager.Failed: return qsTr("Failed: %1").arg(model.errorMessage)
                        case OpmlManager.Skipped: return qsTr("Skipped")
                        default: return qsTr("Pending")
                        }
                    }
                }
            }
        }
        VerticalScrollDecorator {}
    }
}

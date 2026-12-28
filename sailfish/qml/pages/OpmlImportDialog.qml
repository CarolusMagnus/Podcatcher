// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick 2.6
import Sailfish.Silica 1.0
import harbour.podcatcher 1.0

Dialog {
    id: dialog
    property Item returnPage
    allowedOrientations: Orientation.All
    canAccept: opmlManager.selectedCount > 0 && !opmlManager.importRunning
    acceptDestination: Component { OpmlImportProgressDialog {} }
    acceptDestinationProperties: ({ returnPage: dialog.returnPage })
    onAccepted: opmlManager.startImport()
    onRejected: opmlManager.clear()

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
            text: qsTr("Selected: %1 of %2").arg(opmlManager.selectedCount).arg(opmlManager.count)
        }
        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            visible: opmlManager.invalidCount + opmlManager.duplicateCount > 0
            font.pixelSize: Theme.fontSizeSmall
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            bottomPadding: Theme.paddingMedium
            color: Theme.secondaryColor
            text: qsTr("Ignored: %1 invalid, %2 duplicates")
                  .arg(opmlManager.invalidCount).arg(opmlManager.duplicateCount)
        }
    }

    SilicaListView {
        id: list
        anchors.top: parent.top
        anchors.bottom: summary.top
        width: parent.width
        clip: true
        spacing: 1
        model: opmlManager
        PullDownMenu {
            MenuItem {
                text: qsTr("Clear selection")
                enabled: opmlManager.selectedCount > 0
                onClicked: opmlManager.deselectAll()
            }
            MenuItem {
                text: qsTr("Select all")
                onClicked: opmlManager.selectAll()
            }
        }
        header: DialogHeader {
            width: list.width
            acceptText: qsTr("Import")
        }
        delegate: ListItem {
            id: row
            width: list.width
            contentHeight: Math.max(Theme.itemSizeLarge, details.height)
            readonly property bool selectable: model.importState === OpmlManager.Available
                                               || model.importState === OpmlManager.Failed
            readonly property bool inView: dialog.status === PageStatus.Active
                                           && y + height > list.contentY && y < list.contentY + list.height
            onInViewChanged: if (inView) opmlManager.requestLogo(index)
            Component.onCompleted: if (inView) opmlManager.requestLogo(index)
            enabled: selectable && !opmlManager.importRunning
            onClicked: opmlManager.setSelected(index, !model.selected)

            OpmlPodcastCover {
                id: cover
                sourceUrl: model.logoUrl
                loading: model.logoLoading
            }
            Column {
                id: details
                anchors.left: cover.right
                anchors.leftMargin: Theme.paddingMedium
                anchors.right: toggle.left
                anchors.verticalCenter: parent.verticalCenter
                Label {
                    width: parent.width
                    text: model.title
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    font.pixelSize: Theme.fontSizeMedium
                    color: row.highlighted ? Theme.highlightColor : Theme.primaryColor
                }
                Label {
                    width: parent.width
                    textFormat: Text.PlainText
                    text: {
                        switch (model.importState) {
                        case OpmlManager.Subscribed: return qsTr("Already subscribed")
                        case OpmlManager.Archived: return qsTr("Archived")
                        case OpmlManager.Imported: return qsTr("Imported")
                        case OpmlManager.Skipped: return qsTr("Skipped")
                        case OpmlManager.Failed: return model.errorMessage
                        default: return model.feedUrl.toString()
                        }
                    }
                    font.pixelSize: Theme.fontSizeTiny
                    color: model.importState === OpmlManager.Failed ? Theme.errorColor : Theme.secondaryColor
                    truncationMode: TruncationMode.Elide
                }
            }
            Switch {
                id: toggle
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                visible: row.selectable
                checked: model.selected
                automaticCheck: false
                onClicked: opmlManager.setSelected(index, !model.selected)
            }
        }
        VerticalScrollDecorator {}
    }
}

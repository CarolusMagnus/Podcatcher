// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick 2.0
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0

MenuItem {
    id: item
    property Item hostPage
    property Item returnPage
    property url chosenFile

    text: qsTr("Import OPML")
    enabled: !opmlManager.importRunning
    onClicked: pageStack.push(picker)

    InfoBanner {
        id: banner
        parent: item.hostPage
        z: 10
    }

    Component {
        id: picker
        FilePickerPage {
            title: qsTr("Select OPML file")
            nameFilters: ["*.opml", "*.xml"]
            onSelectedContentChanged: item.chosenFile = selectedContent
        }
    }

    // The picker pops its directory stack after setting selectedContent.
    Connections {
        target: item.hostPage
        onStatusChanged: {
            if (item.hostPage.status === PageStatus.Active && item.chosenFile.toString()) {
                var file = item.chosenFile
                item.chosenFile = ""
                if (opmlManager.loadOpml(file)) {
                    pageStack.push(Qt.resolvedUrl("OpmlImportDialog.qml"), { returnPage: item.returnPage })
                } else {
                    banner.text = opmlManager.errorMessage
                    banner.show()
                }
            }
        }
    }
}

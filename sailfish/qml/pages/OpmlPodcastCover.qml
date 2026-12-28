// SPDX-License-Identifier: GPL-2.0-or-later
import QtQuick 2.6
import Sailfish.Silica 1.0

Item {
    id: cover
    property url sourceUrl
    property bool loading
    anchors.left: parent.left
    anchors.verticalCenter: parent.verticalCenter
    width: Theme.itemSizeLarge
    height: width

    PodcastChannelLogo {
        id: artwork
        anchors.fill: parent
        channelLogo: cover.sourceUrl.toString()
        useThumbnail: channelLogo.indexOf("file:") === 0
        asynchronous: true
        fillMode: Image.PreserveAspectFit
        horizontalAlignment: Image.AlignLeft
        visible: status === Image.Ready && !cover.loading
    }
    BusyIndicator {
        anchors.centerIn: parent
        size: BusyIndicatorSize.Small
        running: cover.loading || artwork.status === Image.Loading
    }
    PodcastChannelLogo {
        anchors.fill: parent
        visible: artwork.status === Image.Error && !cover.loading
    }
}

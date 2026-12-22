/**
 * This file is part of Podcatcher for N9.
 * Author: Johan Paul (johan.paul@gmail.com)
 *
 * Podcatcher for N9 is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Podcatcher for N9 is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Podcatcher for N9.  If not, see <http://www.gnu.org/licenses/>.
 */
import QtQuick 2.6
import QtMultimedia 5.6

import Sailfish.Silica 1.0
import  org.nemomobile.configuration 1.0

//import org.nemomobile.mpris 1.0
import Amber.Mpris 1.0 //Requires SailfishOS 4.3

Page {
    id: playerPage

    signal playStream(string url, string title)
    signal playFile(string fileName)
    signal stopStream(string url)
    signal endOfMedium(string url)
    signal pause()

    property string title : mediaMetaDataExtractor.title
    property bool playing : audioPlayer.playbackState === Audio.PlayingState
    property bool paused: audioPlayer.playbackState === Audio.PausedState
    property bool active: audioPlayer.source !== "" //paused || playing
    property bool waitForSeeking: false
    property bool streaming: false
    property bool previouslyPlayed: false


    ConfigurationValue{
        id: lastPosition
        key: ""
        defaultValue: 0
    }

    function durationText(curPos) {
        var curPosSecs = Math.floor((parseInt(curPos) / 1000));

        var curPlayTimeSecs = (curPosSecs % 60);
        var curPlayTimeMins = Math.floor((curPosSecs / 60));
        var curPlayTimeHours = Math.floor((curPosSecs / 3600));

        if (curPlayTimeHours == 0) {
            curPlayTimeHours = ""
        } else if (curPlayTimeHours < 10) {
            curPlayTimeHours = "0" + curPlayTimeHours.toString();
        }

        if (curPlayTimeHours > 0) {
            curPlayTimeMins = curPlayTimeMins % 60;
        }

        if (curPlayTimeSecs < 10) {
            curPlayTimeSecs = "0" + curPlayTimeSecs;
        }

        if (curPlayTimeMins < 10) {
            curPlayTimeMins = "0" + curPlayTimeMins;
        }

        if (curPlayTimeHours.toString().length > 0) {
            curPlayTimeHours = curPlayTimeHours + " : ";
        }

        var playtimeString = curPlayTimeHours.toString() + curPlayTimeMins.toString() + " : " + curPlayTimeSecs.toString();

        return playtimeString;
    }

    onStatusChanged:{
        if (status === PageStatus.Deactivating)
            speedOverlay.visible = false
        if(status ===PageStatus.Activating)
            chapterPanel.hide(true);
    }

    PageHeader{
        id: header
        title: qsTr("Player")
    }

    function setPlaybackSpeed(speed) {
        if (!audioPlayer.seekable || speed === audioPlayer.playbackRate)
            return

        audioPlayer.playbackRate = speed
        // Sailfish GStreamer needs a positioned seek to apply the new rate.
        // Qt can discard a seek to the exact current position.
        var pos = audioPlayer.position
        audioPlayer.seek(pos + 1)
    }

    Column {
        id: buttonGroup
        spacing: Theme.paddingMedium
        width: parent.width
        anchors.top: header.bottom
        anchors.bottom: parent.bottom
        anchors.margins: Theme.paddingMedium
        anchors.bottomMargin: Theme.paddingLarge

        Image {
            id: cover

            width: parent.width/*+2*Theme.paddingMedium*/
            height: width
            anchors.horizontalCenter: parent.horizontalCenter
            visible: playerPage.isLandscape ? false : true
            cache: false
            fillMode: Image.PreserveAspectCrop
        }


        Label {
            id: titleLabel
            text: title
            width: parent.width -2*Theme.horizontalPageMargin
            height: Text.paintedHeight
            anchors.horizontalCenter: parent.horizontalCenter
            wrapMode:Text.WrapAtWordBoundaryOrAnywhere
            //elide: Text.ElideRight
            horizontalAlignment: Text.AlignHCenter
            font.pixelSize: Theme.fontSizeSmall
        }


        Slider{

            property int position: audioPlayer.position

            id: playbackPosition
            width: parent.width
            //height: Theme.iconSizeMedium
            minimumValue: 0
            maximumValue: audioPlayer.duration?audioPlayer.duration:1
            value: audioPlayer.position
            //enabled: audioPlayer.seekable
            //handleVisible: true


            onPositionChanged: {
                if (!pressed) {
                    value = position
                }
            }
            onReleased: {
                if (audioPlayer.seekable) {
                    audioPlayer.seek(value);
                }
            }
        }

        Row {
            id: btnRow
            spacing: Theme.paddingSmall
            anchors.horizontalCenter: parent.horizontalCenter


            IconButton {
                id: rewBtn
                icon.source: "image://theme/icon-m-left?" + (pressed
                                                             ? Theme.highlightColor
                                                             : Theme.primaryColor)
                onClicked: {
                    console.log("Setting audio position to " + audioPlayer.position - 10000 + "s")
                    audioPlayer.seek(audioPlayer.position - 10000);
                }

                enabled: audioPlayer.playbackState == Audio.PlayingState ||
                         audioPlayer.playbackState == Audio.PausedState
            }


            IconButton {
                id: playBtn
                icon.source: (audioPlayer.playbackState !== Audio.PlayingState)?
                                 ("image://theme/icon-m-play?" + (pressed
                                                                  ? Theme.highlightColor
                                                                  : Theme.primaryColor)):
                                 ("image://theme/icon-m-pause?" + (pressed
                                                                   ? Theme.highlightColor
                                                                   : Theme.primaryColor))

                onClicked: {
                    if (audioPlayer.playbackState !== Audio.PlayingState)
                        audioPlayer.play();
                    else
                        audioPlayer.pause();
                }
            }

            IconButton {
                id: speedBtn
                Label {
                    id: speedLabel
                    anchors.centerIn: parent
                    text: Number(audioPlayer.playbackRate.toFixed(2)) + "×"
                    font.pixelSize: Theme.fontSizeSmall
                    color: speedBtn.highlighted ? Theme.highlightColor : Theme.primaryColor
                }
                width: Math.max(Theme.itemSizeSmall, speedLabel.implicitWidth + Theme.paddingSmall)
                enabled: audioPlayer.seekable
                onClicked: {
                    speedSlider.value = audioPlayer.playbackRate
                    speedOverlay.visible = true
                }
            }

            IconButton {
                id:ffBtn
                icon.source: "image://theme/icon-m-right?" + (pressed
                                                              ? Theme.highlightColor
                                                              : Theme.primaryColor)

                enabled: audioPlayer.playbackState === Audio.PlayingState ||
                         audioPlayer.playbackState === Audio.PausedState


                onClicked: {
                    console.log("Setting audio position to " + audioPlayer.position + 10000 + "s")
                    //audioPlayer.position = audioPlayer.position + 10000
                    audioPlayer.seek(audioPlayer.position + 10000);
                }
            }

            IconButton{
                id: chapBtn

                icon.source: "image://theme/icon-m-events?" + (pressed
                                                               ? Theme.highlightColor
                                                               : Theme.primaryColor)

                onClicked: {
                    chapterPanel.open?chapterPanel.hide():chapterPanel.show();
                    console.log(channelsModel.count)
                }

                visible: chapterModel.count > 0;
            }
        }

        Label {
            id: durationLabel
            text: durationText(audioPlayer.position) + "/" + durationText(audioPlayer.duration);
            font.pixelSize: Theme.fontSizeTiny
            anchors.horizontalCenter: parent.horizontalCenter
        }
    }


    MouseArea {
        id: speedOverlay
        anchors.fill: parent
        visible: false
        z: 10
        onClicked: visible = false

        Rectangle {
            width: parent.width - 2 * Theme.horizontalPageMargin
            height: speedSlider.height + speedLimits.height + 2 * Theme.paddingSmall
            anchors.horizontalCenter: parent.horizontalCenter
            y: Math.max(Theme.paddingSmall,
                        buttonGroup.y + btnRow.y - height - Theme.paddingSmall)
            radius: Theme.paddingMedium
            color: Theme.overlayBackgroundColor

            Slider {
                id: speedSlider
                width: parent.width
                minimumValue: 0.75
                maximumValue: 2
                stepSize: 0.25
                leftMargin: Theme.horizontalPageMargin
                rightMargin: Theme.horizontalPageMargin
                valueText: Number(value.toFixed(2)) + "×"
                onReleased: playerPage.setPlaybackSpeed(value)
            }

            Item {
                id: speedLimits
                anchors.top: speedSlider.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.margins: Theme.paddingSmall
                height: slowSpeed.height

                Label {
                    id: slowSpeed
                    anchors.left: parent.left
                    text: "0.75×"
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                }

                Label {
                    anchors.right: parent.right
                    text: "2×"
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                }
            }
        }
    }


    DockedPanel{
        id:chapterPanel

        //        dock: Dock.Right

        //        width: parent.width/2
        //        height: cover.height
        //        anchors.top: cover.top

        dock: Dock.Top
        width: parent.width
        height: cover.height + header.height + Theme.paddingMedium

        open: false
        clip: true

        Rectangle{
            anchors.fill: parent

            //color: Theme.highlightBackgroundColor
            color: Theme.overlayBackgroundColor

        }


        SilicaListView{
            id: chapterList
            model: chapterModel

            anchors.fill: parent

            header: Label{
                text: qsTr("Chapters")
                font.family: Theme.fontFamilyHeading
                font.pixelSize: Theme.fontSizeLarge
                anchors.leftMargin: Theme.horizontalPageMargin
                anchors.rightMargin: Theme.horizontalPageMargin
                anchors.left: parent.left
                anchors.right: parent.right
            }


            delegate: ListItem{
                id: chapterItem
                width: parent.width
                contentHeight: Math.max(chapTitleLabel.height+Theme.paddingMedium, chapImage.height)
                Image {
                    id: chapImage
                    source: "image://coverArt/chapter_"+index
                    width: Theme.itemSizeSmall
                    height: Theme.itemSizeSmall
                    fillMode: Image.PreserveAspectFit
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                }

                Text{
                    id: chapTitleLabel
                    anchors.leftMargin: Theme.horizontalPageMargin
                    anchors.rightMargin: Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: chapImage.right
                    anchors.right: parent.right
                    text: title
                    color: chapterItem.highlighted ? Theme.highlightColor : Theme.primaryColor
                    font.pixelSize: Theme.fontSizeMedium
                    height: Text.paintedHeight
                    wrapMode: Text.WordWrap
                }

                onClicked: audioPlayer.seek(start)
            }

        }
    }


    onPlayStream: {
        previouslyPlayed=false;
        chapterPanel.hide(true);
        audioPlayer.pause();
        audioPlayer.source = url;
        playerPage.title = title;
        audioPlayer.play();
        streaming = true;
    }


    onPlayFile: {
        streaming = false;
        previouslyPlayed=false;

        chapterPanel.hide(true);

        var hash = Qt.md5(fileName);
        lastPosition.key = "/apps/ControlPanel/Podcatcher/position/"+hash;
        console.log("Last position key: "+lastPosition.key)


        audioPlayer.source = fileName;

        if(lastPosition.value >0 && !audioPlayer.seekable){
            console.log("Seeking not yet possible!");
            waitForSeeking = true;
            audioPlayer.muted = true;
            audioPlayer.play();
        }else{
            audioPlayer.seek(lastPosition.value);
            audioPlayer.pause();
            audioPlayer.play();
        }
    }

    onPause: {
        audioPlayer.pause();
    }

    // Let the media backend finish stopping before starting the next file.
    Timer {
        id: endOfMediumTimer
        interval: 0
        repeat: false
        property string finishedSource

        onTriggered: {
            if (audioPlayer.source.toString() === finishedSource
                    && audioPlayer.playbackState === Audio.StoppedState)
                appWindow.endOfMedium(finishedSource);
        }
    }

    Audio {
        id: audioPlayer

        onPlaying: {
            console.log("Ok, we started playing...");
            console.log("Current position: "+position)
            console.log("Total duration" + duration)
            mpris.playbackStatus = Mpris.Playing
            previouslyPlayed=true;
        }

        onPaused: {
            if(!waitForSeeking && seekable){
                lastPosition.value = position
                console.log("remembering position: " + position)
            }
            mpris.playbackStatus = Mpris.Paused
        }

        onStopped: {
            mpris.playbackStatus = Mpris.Stopped

            if (previouslyPlayed && !streaming) {
                previouslyPlayed = false;
                endOfMediumTimer.finishedSource = source.toString();
                endOfMediumTimer.restart();
            }

            /*
            We cannot save the position since it is already cleared
            */
        }

        onPositionChanged: {
            chapterModel.position=audioPlayer.position;
        }

        onSourceChanged: {
            mediaMetaDataExtractor.inspect(source);
            console.log("Last position key: "+lastPosition.key);
            console.log("Last position: "+lastPosition.value);
            cover.source = '';
            cover.source = 'image://coverArt/cover';


            /*
            var infos = mpris.metadata;
            infos[Mpris.metadataToString(Mpris.Artist)] = [mediaMetaDataExtractor.artist]
            infos[Mpris.metadataToString(Mpris.Title)] = mediaMetaDataExtractor.title
            mpris.metadata = infos;
            */

//            var artist = "";

//            if (audioPlayer.metaData.albumArtist !== undefined )
//                artist = audioPlayer.metaData.albumArtist;
//            else if (audioPlayer.metaData.contributingArtist !== undefined)
//                artist = audioPlayer.metaData.contributingArtist;
//            else if (audioPlayer.metaData.composer !== undefined)
//                artist = audioPlayer.metaData.composer;

//            console.log("AlbumArtist: "+audioPlayer.metaData.albumArtist);
//            console.log("ContributingArtist: "+audioPlayer.metaData.contributingArtist);
//            console.log("Composer: "+audioPlayer.metaData.composer);

            mpris.metaData.title =  mediaMetaDataExtractor.title;
            mpris.metaData.contributingArtist =mediaMetaDataExtractor.artist;
            mpris.metaData.albumTitle = mediaMetaDataExtractor.podcast;
            mpris.canSeek = audioPlayer.seekable;
        }

        onStatusChanged: {
            var statusNames= ["NoMedia", "Loading", "Loaded", "Buffering", "Stalled", "Buffered", "EndOfMedia", "InvalidMedia", "UnknownStatus"];
            console.log("Status changed: "+ statusNames[status])
            console.log("Playback position: "+ position);

            /*if (statusNames[status]=="InvalidMedia" && duration-position<5000){
                console.log("End of medium!"+Math.abs(position-duration))
                //appWindow.endOfMedium(source);
            }*/
        }


        onPlaybackRateChanged: {
            if (!speedSlider.pressed)
                speedSlider.value = playbackRate
        }

        onSeekableChanged: {
            if (!seekable)
                speedOverlay.visible = false
            if (waitForSeeking){
                console.log("Stop muted playback, since we now know the durations and can seek.")
                var wasNotPaused = audioPlayer.playbackState !== Audio.PausedState
                audioPlayer.pause();
                audioPlayer.muted=false;
                waitForSeeking = false;

                audioPlayer.seek(lastPosition.value);
                if (wasNotPaused)
                    audioPlayer.play();
            }
        }
    }

    MprisPlayer {
        id: mpris
        serviceName: "podcatcher"

        identity: "Podcatcher"
        supportedUriSchemes: ["file"]
        supportedMimeTypes: ["audio/x-wav", "audio/x-vorbis+ogg", "audio/mpeg", "audio/mp4a-latm", "audio/x-aiff"]
        // Mpris2 Player Interface
        canControl: true

        canGoNext: audioPlayer.position !== audioPlayer.duration
        canGoPrevious: audioPlayer.position !== 0
        canPause: true
        canPlay: true

        minimumRate: 0.75
        maximumRate: 2
        rate: audioPlayer.playbackRate
        onRateRequested: {
            if (rate === 0)
                audioPlayer.pause()
            else if (rate >= minimumRate && rate <= maximumRate)
                playerPage.setPlaybackSpeed(rate)
        }

        canSeek: false
        hasTrackList: false
        playbackStatus: Mpris.Paused
        loopStatus: Mpris.LoopNone//Mpris.Nonemax
        shuffle: false
        volume: 1.0
        onPauseRequested: {
            console.log("MPRIS: Pause Requested");
            audioPlayer.pause();
        }

        onPlayRequested: {
            console.log("MPRIS: Play Requested");
            audioPlayer.play()
        }

        onPlayPauseRequested:{ console.log("MPRIS: PlayPause Requested");
            if (audioPlayer.playbackState===Audio.PlayingState)
                audioPlayer.pause();
            else
                audioPlayer.play();
        }
        onStopRequested: {
            console.log("MPRIS: Stop Requested")
            audioPlayer.stop();
        }
        onNextRequested: {
            audioPlayer.seek(audioPlayer.position + 10000);
        }

        onPreviousRequested: {
            audioPlayer.seek(audioPlayer.position - 10000);
        }

        //metadata handling
        function updateMetaData(){
            /*
            var infos = mpris.metadata;

            infos[Mpris.metadataToString(Mpris.Artist)] = [mediaMetaDataExtractor.artist]
            infos[Mpris.metadataToString(Mpris.Title)] = mediaMetaDataExtractor.title
            mpris.metadata = infos;
            */

            Mpris.metaData.albumArtist = mediaMetaDataExtractor.artist;
            Mpris.metaData.title = mediaMetaDataExtractor.title;

        }
    }

Component.onCompleted: {
    chapterModel.onCurrentChapterChanged.connect(function() {
            console.log("Current chapter changed!");
            var index = chapterModel.currentChapter;

            if (index === -1){
                cover.source = 'image://coverArt/cover';
                console.log("Resetting current cover to episode cover");
            }else{
                cover.source = 'image://coverArt/chapter_'+index;
                console.log("Setting current cover to chapter picture "+index);
            }

        })
    }

}

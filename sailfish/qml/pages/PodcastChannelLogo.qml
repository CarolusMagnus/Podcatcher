/**
 * This file is part of Podcatcher for Sailfish OS.
 * Authors: Johan Paul (johan.paul@gmail.com)
 *          Moritz Carmesin (carolus@carmesinus.de)
 *
 * Podcatcher for Sailfish OS is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Podcatcher for Sailfish OS is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Podcatcher for Sailfish OS.  If not, see <http://www.gnu.org/licenses/>.
 */
import QtQuick 2.0

Image {
    property string channelLogo
    property bool useThumbnail: false
    source: {
        if (!channelLogo)
            return "qrc:///gfx/Podcatcher_generic_podcast_cover.png"
        return useThumbnail ? "image://channelthumbnail/" + channelLogo : channelLogo
    }
    asynchronous: useThumbnail
    fillMode: useThumbnail ? Image.PreserveAspectFit : Image.Stretch
    horizontalAlignment: useThumbnail ? Image.AlignLeft : Image.AlignHCenter
    verticalAlignment: Image.AlignVCenter
    smooth: true
    sourceSize.width: width
    sourceSize.height: height
}

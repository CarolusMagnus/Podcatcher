import QtQuick 2.0
import Sailfish.Share 1.0

ShareAction {
    id: action
    title: qsTr("Share episode")
    mimeType: "text/x-url"

    function share(url, linkTitle) {
        if (!url)
            return
        action.resources = [{
            "type": action.mimeType,
            "status": url,
            "linkTitle": linkTitle
        }]
        action.trigger()
    }
}

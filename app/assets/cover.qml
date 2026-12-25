// SPDX-License-Identifier: MIT
// Active Frame: what the minimised app shows on the home screen.
// The Passport has two sizes, 440x486 and (with more than six open apps) 440x195,
// and wants a MultiCover with one cover for each.
import bb.cascades 1.4

MultiCover {
    SceneCover {
        MultiCover.level: CoverDetailLevel.High
        content: Container {
            background: Color.create("#24304a")
            layout: StackLayout {
            }
            attachedObjects: [
                LayoutUpdateHandler {
                    onLayoutFrameChanged: _weather.log("home screen frame, large: " + layoutFrame.width + "x" + layoutFrame.height)
                }
            ]
            Container {
                horizontalAlignment: HorizontalAlignment.Fill
                layoutProperties: StackLayoutProperties {
                    spaceQuota: 1
                }
                leftPadding: 20
                rightPadding: 20
                topPadding: 16
                Label {
                    text: _weather.hasPlace ? _weather.placeName : qsTr("No place yet")
                    textStyle.color: Color.White
                    textStyle.base: SystemDefaults.TextStyles.TitleText
                }
                ImageView {
                    visible: _weather.current.icon != undefined
                    imageSource: _weather.current.icon != undefined ? "asset:///images/w_" + _weather.current.icon + ".png" : ""
                    preferredWidth: 110
                    preferredHeight: 110
                }
                Label {
                    text: _weather.current.temp != undefined ? _weather.current.temp : qsTr("No forecast yet")
                    textStyle.color: Color.White
                    textStyle.base: SystemDefaults.TextStyles.BigText
                }
                Label {
                    text: _weather.current.text != undefined ? _weather.current.text : ""
                    textStyle.color: Color.create("#c6d0de")
                    textStyle.base: SystemDefaults.TextStyles.BodyText
                }
            }
            // Weather warning for the place, as a coloured strip at the bottom.
            Container {
                horizontalAlignment: HorizontalAlignment.Fill
                visible: _alerts.available && _alerts.level >= 1
                background: _alerts.level == 3 ? Color.create("#c8102e") : (_alerts.level == 2 ? Color.create("#ff9a1f") : Color.create("#ffe03d"))
                leftPadding: 20
                rightPadding: 20
                topPadding: 6
                bottomPadding: 6
                Label {
                    text: _alerts.barText
                    textStyle.color: _alerts.level == 3 ? Color.White : Color.Black
                    textStyle.base: SystemDefaults.TextStyles.SmallText
                }
            }
        }
    }
    SceneCover {
        MultiCover.level: CoverDetailLevel.Medium
        content: Container {
            background: Color.create("#24304a")
            layout: StackLayout {
            }
            attachedObjects: [
                LayoutUpdateHandler {
                    onLayoutFrameChanged: _weather.log("home screen frame, small: " + layoutFrame.width + "x" + layoutFrame.height)
                }
            ]
            Container {
                horizontalAlignment: HorizontalAlignment.Fill
                layoutProperties: StackLayoutProperties {
                    spaceQuota: 1
                }
                leftPadding: 16
                rightPadding: 16
                topPadding: 8
                Label {
                    text: _weather.hasPlace ? _weather.placeName : qsTr("No place yet")
                    textStyle.color: Color.White
                    textStyle.base: SystemDefaults.TextStyles.SmallText
                }
                Label {
                    text: _weather.current.temp != undefined ? _weather.current.temp + "  " + _weather.current.text : qsTr("No forecast yet")
                    textStyle.color: Color.White
                    textStyle.base: SystemDefaults.TextStyles.BodyText
                }
            }
            // The colour alone: there is no room for the text of the warning.
            Container {
                horizontalAlignment: HorizontalAlignment.Fill
                visible: _alerts.available && _alerts.level >= 1
                background: _alerts.level == 3 ? Color.create("#c8102e") : (_alerts.level == 2 ? Color.create("#ff9a1f") : Color.create("#ffe03d"))
                preferredHeight: 20
            }
        }
    }
}

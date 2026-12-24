// SPDX-License-Identifier: MIT
// Active Frame: what the minimised app shows on the home screen.
import bb.cascades 1.4

SceneCover {
    content: Container {
        background: Color.create("#24304a")
        layout: DockLayout {
        }
        Container {
            horizontalAlignment: HorizontalAlignment.Fill
            verticalAlignment: VerticalAlignment.Fill
            leftPadding: 16
            rightPadding: 16
            topPadding: 12
            bottomPadding: 12
            Label {
                text: _weather.hasPlace ? _weather.placeName : qsTr("No place yet")
                textStyle.color: Color.White
                textStyle.base: SystemDefaults.TextStyles.SubtitleText
            }
            Container {
                layout: StackLayout {
                    orientation: LayoutOrientation.LeftToRight
                }
                visible: _weather.current.temp != undefined
                ImageView {
                    imageSource: _weather.current.icon != undefined ? "asset:///images/w_" + _weather.current.icon + ".png" : ""
                    preferredWidth: 96
                    preferredHeight: 96
                    verticalAlignment: VerticalAlignment.Center
                }
                Label {
                    text: _weather.current.temp != undefined ? _weather.current.temp : ""
                    textStyle.color: Color.White
                    textStyle.fontSize: FontSize.PointValue
                    textStyle.fontSizeValue: 22
                    verticalAlignment: VerticalAlignment.Center
                }
            }
            Label {
                text: _weather.current.text != undefined ? _weather.current.text : ""
                textStyle.color: Color.create("#c6d0de")
                multiline: true
            }
            Label {
                text: _weather.current.feels != undefined ? _weather.current.feels : ""
                textStyle.color: Color.create("#c6d0de")
                textStyle.base: SystemDefaults.TextStyles.SmallText
            }
        }
        // Weather warning for the place, as a coloured strip at the bottom.
        Container {
            horizontalAlignment: HorizontalAlignment.Fill
            verticalAlignment: VerticalAlignment.Bottom
            visible: _weather.hasPlace && _alerts.available && _alerts.level >= 1
            background: Color.create(_alerts.level == 3 ? "#c8102e" : (_alerts.level == 2 ? "#ff9a1f" : "#ffe03d"))
            leftPadding: 16
            rightPadding: 16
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

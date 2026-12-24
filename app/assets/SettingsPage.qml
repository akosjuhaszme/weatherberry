// SPDX-License-Identifier: MIT
import bb.cascades 1.4

Page {
    titleBar: TitleBar {
        title: qsTr("Settings")
    }
    ScrollView {
        Container {
            leftPadding: ui.du(2)
            rightPadding: ui.du(2)
            topPadding: ui.du(2)
            Header {
                title: qsTr("Units")
            }
            RadioGroup {
                Option {
                    text: qsTr("Metric (°C, km/h, mm)")
                    selected: !_weather.imperial
                }
                Option {
                    text: qsTr("Imperial (°F, mph, in)")
                    selected: _weather.imperial
                }
                onSelectedIndexChanged: _weather.imperial = selectedIndex == 1
            }
            Header {
                title: qsTr("Location")
            }
            Container {
                topPadding: ui.du(1)
                layout: StackLayout {
                    orientation: LayoutOrientation.LeftToRight
                }
                Label {
                    text: qsTr("My location as the first place")
                    multiline: true
                    verticalAlignment: VerticalAlignment.Center
                    layoutProperties: StackLayoutProperties {
                        spaceQuota: 1
                    }
                }
                ToggleButton {
                    checked: _weather.useLocation
                    onCheckedChanged: _weather.useLocation = checked
                }
            }
            Label {
                text: _weather.locationNote
                visible: _weather.locationNote != ""
                multiline: true
            }
            Label {
                text: qsTr("Uses GPS, and indoors the nearby Wi-Fi networks (needs the Location and Wi-Fi permissions and location services on). If there is no fix, the last known position or your next saved place is shown. The position is not saved in the log.")
                multiline: true
                textStyle.base: SystemDefaults.TextStyles.SmallText
            }
            Label {
                text: qsTr("Swipe left or right on the weather to move between your places.")
                multiline: true
                textStyle.base: SystemDefaults.TextStyles.SmallText
            }
        }
    }
}

// SPDX-License-Identifier: MIT
import bb.cascades 1.4

Page {
    id: settingsPage
    property variant navPane // set by main.qml
    attachedObjects: [
        ComponentDefinition {
            id: logPageDefinition
            source: "asset:///LogPage.qml"
        }
    ]
    onCreationCompleted: _background.reload()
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
            Header {
                title: qsTr("Warning notifications")
            }
            DropDown {
                title: qsTr("Check in the background")
                selectedIndex: _background.minutes == 0 ? 0 : (_background.minutes == 30 ? 2 : 1)
                onSelectedValueChanged: _background.minutes = selectedValue
                Option {
                    text: qsTr("Off")
                    value: 0
                }
                Option {
                    text: qsTr("Every hour")
                    value: 60
                }
                Option {
                    text: qsTr("Every 30 minutes")
                    value: 30
                }
            }
            Label {
                text: qsTr("New HungaroMet warnings for the chosen place appear in the Hub, also while the app is closed. If it has no position or is abroad, your first saved place in Hungary is watched. Places outside Hungary are only checked while the app is open. Checks can be late: do not rely on them alone for your safety.")
                multiline: true
                textStyle.base: SystemDefaults.TextStyles.SmallText
            }
            Container {
                layout: StackLayout {
                    orientation: LayoutOrientation.LeftToRight
                }
                Label {
                    text: qsTr("Pop-up for orange and red")
                    multiline: true
                    verticalAlignment: VerticalAlignment.Center
                    layoutProperties: StackLayoutProperties {
                        spaceQuota: 1
                    }
                }
                ToggleButton {
                    verticalAlignment: VerticalAlignment.Center
                    checked: _background.popup
                    onCheckedChanged: _background.popup = checked
                }
            }
            Label {
                text: qsTr("New orange and red warnings also open a window with buttons over whatever is on the screen.")
                multiline: true
                textStyle.base: SystemDefaults.TextStyles.SmallText
            }
            Label {
                text: _background.lastCheck
                multiline: true
                textStyle.base: SystemDefaults.TextStyles.SmallText
            }
            Button {
                text: qsTr("Send a test notification")
                horizontalAlignment: HorizontalAlignment.Fill
                onClicked: _background.tryNow()
            }
            Label {
                text: qsTr("With pop-ups turned on, a test pop-up follows after ten seconds: leave the app to see it over another screen.")
                multiline: true
                visible: _background.popup
                textStyle.base: SystemDefaults.TextStyles.SmallText
            }
            Header {
                topMargin: ui.du(3)
                title: qsTr("Problem report")
            }
            Button {
                text: qsTr("Open the log")
                horizontalAlignment: HorizontalAlignment.Fill
                onClicked: settingsPage.navPane.push(logPageDefinition.createObject())
            }
        }
    }
}

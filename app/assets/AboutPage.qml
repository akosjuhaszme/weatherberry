// SPDX-License-Identifier: MIT
import bb.cascades 1.4

// What the app is, how to use it, and what changed (Changelog.qml).
Page {
    id: aboutPage
    property variant navPane // set by main.qml
    titleBar: TitleBar {
        title: qsTr("About")
    }
    attachedObjects: [
        ComponentDefinition {
            id: feedbackPageDefinition
            source: "asset:///FeedbackPage.qml"
        },
        Invocation {
            id: kofiInvoke
            query: InvokeQuery {
                uri: "https://ko-fi.com/akosjuhaszme"
                invokeTargetId: "sys.browser"
            }
        },
        Invocation {
            id: repoInvoke
            query: InvokeQuery {
                uri: "https://github.com/akosjuhaszme/weatherberry"
                invokeTargetId: "sys.browser"
            }
        }
    ]
    Container {
        Container {
            horizontalAlignment: HorizontalAlignment.Fill
            leftPadding: ui.du(2)
            rightPadding: ui.du(2)
            topPadding: ui.du(1)
            bottomPadding: ui.du(1)
            SegmentedControl {
                id: tabs
                horizontalAlignment: HorizontalAlignment.Fill
                Option {
                    text: qsTr("About")
                    selected: true
                }
                Option {
                    text: qsTr("Help")
                }
                Option {
                    text: qsTr("Changelog")
                }
                onSelectedIndexChanged: scroller.scrollToPoint(0, 0, ScrollAnimation.None)
            }
        }
        ScrollView {
            id: scroller
            horizontalAlignment: HorizontalAlignment.Fill
            layoutProperties: StackLayoutProperties {
                spaceQuota: 1
            }
            Container {
                horizontalAlignment: HorizontalAlignment.Fill
                bottomPadding: ui.du(3)

                // About
                Container {
                    visible: tabs.selectedIndex == 0
                    horizontalAlignment: HorizontalAlignment.Fill
                    Container {
                        horizontalAlignment: HorizontalAlignment.Fill
                        leftPadding: ui.du(2)
                        rightPadding: ui.du(2)
                        topPadding: ui.du(2)
                        bottomPadding: ui.du(2)
                        ImageView {
                            imageSource: "asset:///icon.png"
                            horizontalAlignment: HorizontalAlignment.Center
                            scalingMethod: ScalingMethod.AspectFit
                            preferredWidth: ui.du(11)
                            preferredHeight: ui.du(11)
                        }
                        Label {
                            text: "WeatherBerry"
                            textStyle.base: SystemDefaults.TextStyles.BigText
                            horizontalAlignment: HorizontalAlignment.Center
                        }
                        Label {
                            text: qsTr("Version %1").arg(_feedback.version)
                            horizontalAlignment: HorizontalAlignment.Center
                        }
                        Label {
                            text: qsTr("Weather and official warnings for BlackBerry 10")
                            multiline: true
                            horizontalAlignment: HorizontalAlignment.Center
                            textStyle.base: SystemDefaults.TextStyles.SubtitleText
                            textStyle.textAlign: TextAlign.Center
                        }
                    }
                    InfoSection {
                        title: qsTr("About")
                        text: qsTr("Current weather, the next 24 hours and 7 days for your places, with official warnings. No account or key needed.")
                    }
                    InfoSection {
                        title: qsTr("Sources")
                        text: qsTr("Forecasts by Open-Meteo.com (CC BY 4.0).") + "\n" +
                          qsTr("Warnings: Database: Meteorological Database, HungaroMet Nonprofit Zrt. (Hungary); EUMETNET – MeteoAlarm, www.meteoalarm.org (other European countries, terms equivalent to CC BY 4.0).") + "\n" +
                          qsTr("Place data: GeoNames (CC BY 4.0).")
                    }
                    InfoSection {
                        title: qsTr("Your data")
                        text: qsTr("The position of the place you look at goes to Open-Meteo. With My location on, nearby Wi-Fi network addresses are sent to beaconDB to find your position indoors.")
                    }
                    InfoSection {
                        title: qsTr("Licence")
                        text: qsTr("Free software under the MIT licence. Uses Mbed TLS (Apache-2.0).")
                    }
                    Container {
                        horizontalAlignment: HorizontalAlignment.Fill
                        leftPadding: ui.du(2)
                        rightPadding: ui.du(2)
                        bottomPadding: ui.du(2)
                        Button {
                            text: qsTr("Bug report / feedback")
                            horizontalAlignment: HorizontalAlignment.Fill
                            onClicked: aboutPage.navPane.push(feedbackPageDefinition.createObject())
                        }
                        Button {
                            text: qsTr("Source code on GitHub")
                            horizontalAlignment: HorizontalAlignment.Fill
                            onClicked: repoInvoke.trigger("bb.action.OPEN")
                        }
                    }
                    InfoSection {
                        title: qsTr("Support the project")
                        text: qsTr("If WeatherBerry is useful to you, you can support its development on Ko-fi. Scan the code with another phone or open the link.")
                    }
                    Container {
                        horizontalAlignment: HorizontalAlignment.Fill
                        leftPadding: ui.du(2)
                        rightPadding: ui.du(2)
                        // White edge, so that other phones can read the code in the dark theme too.
                        Container {
                            horizontalAlignment: HorizontalAlignment.Center
                            background: Color.White
                            leftPadding: ui.du(1)
                            rightPadding: ui.du(1)
                            topPadding: ui.du(1)
                            bottomPadding: ui.du(1)
                            ImageView {
                                imageSource: "asset:///images/kofi_qr.png"
                                scalingMethod: ScalingMethod.AspectFit
                                preferredWidth: 370
                                preferredHeight: 370
                            }
                        }
                        Label {
                            text: "ko-fi.com/akosjuhaszme"
                            horizontalAlignment: HorizontalAlignment.Center
                        }
                        Button {
                            text: qsTr("Open Ko-fi")
                            horizontalAlignment: HorizontalAlignment.Fill
                            onClicked: kofiInvoke.trigger("bb.action.OPEN")
                        }
                    }
                }

                // Help
                Container {
                    visible: tabs.selectedIndex == 1
                    horizontalAlignment: HorizontalAlignment.Fill
                    InfoSection {
                        title: qsTr("Places")
                        text: qsTr("Places: search for a town and tap it to add it. Tap a saved place to show it, hold it to remove it.") + "\n" +
                          qsTr("Settings: My location, units and warning notifications.")
                    }
                    InfoSection {
                        title: qsTr("Warnings")
                        text: qsTr("A coloured bar on the Current tab shows an active warning. Tap Weather warnings for the full text.") + "\n" +
                          qsTr("Notifications while the app is closed work for places in Hungary.")
                    }
                    InfoSection {
                        title: qsTr("Keys")
                        text: qsTr("N / P: next / previous place") + "\n" +
                          qsTr("A: places") + "\n" +
                          qsTr("D: 7 days") + "\n" +
                          qsTr("W: warnings") + "\n" +
                          qsTr("R: refresh") + "\n" +
                          qsTr("The keys do not work while you are typing in a field.")
                    }
                }

                // Changelog
                Changelog {
                    visible: tabs.selectedIndex == 2
                }
            }
        }
    }
}

// SPDX-License-Identifier: MIT
import bb.cascades 1.4

NavigationPane {
    id: nav
    attachedObjects: [
        ComponentDefinition {
            id: placesPageDefinition
            source: "asset:///PlacesPage.qml"
        },
        ComponentDefinition {
            id: aboutPageDefinition
            source: "asset:///AboutPage.qml"
        },
        ComponentDefinition {
            id: logPageDefinition
            source: "asset:///LogPage.qml"
        }
    ]

    // BB10 application menu (swipe down from the top).
    Menu.definition: MenuDefinition {
        helpAction: HelpActionItem {
            title: qsTr("About")
            onTriggered: nav.push(aboutPageDefinition.createObject())
        }
        actions: [
            ActionItem {
                title: qsTr("Log")
                onTriggered: nav.push(logPageDefinition.createObject())
            }
        ]
    }

    Page {
        id: mainPage
        titleBar: TitleBar {
            title: _weather.placeName
        }
        actions: [
            ActionItem {
                title: qsTr("Places")
                imageSource: "asset:///images/ic_search_white.png"
                ActionBar.placement: ActionBarPlacement.Signature
                onTriggered: nav.push(placesPageDefinition.createObject())
            },
            ActionItem {
                title: qsTr("Refresh")
                imageSource: "asset:///images/ic_refresh.png"
                ActionBar.placement: ActionBarPlacement.OnBar
                enabled: _weather.hasPlace && !_weather.busy
                onTriggered: _weather.refresh()
            }
        ]

        Container {
            leftPadding: ui.du(2)
            rightPadding: ui.du(2)
            topPadding: ui.du(1)

            Container {
                visible: !_weather.hasPlace
                topPadding: ui.du(4)
                Label {
                    text: qsTr("Add a place to see its weather.")
                    multiline: true
                    textStyle.base: SystemDefaults.TextStyles.TitleText
                }
                Button {
                    text: qsTr("Add a place")
                    horizontalAlignment: HorizontalAlignment.Fill
                    onClicked: nav.push(placesPageDefinition.createObject())
                }
            }

            Label {
                text: _weather.status
                visible: _weather.status != ""
                multiline: true
            }

            // Current conditions
            Container {
                visible: _weather.current.temp != undefined
                layout: StackLayout {
                    orientation: LayoutOrientation.LeftToRight
                }
                ImageView {
                    imageSource: _weather.current.icon != undefined ? "asset:///images/w_" + _weather.current.icon + ".png" : ""
                    preferredWidth: ui.du(16)
                    preferredHeight: ui.du(16)
                    scalingMethod: ScalingMethod.AspectFit
                    verticalAlignment: VerticalAlignment.Center
                }
                Container {
                    leftPadding: ui.du(2)
                    verticalAlignment: VerticalAlignment.Center
                    Label {
                        text: _weather.current.temp != undefined ? _weather.current.temp : ""
                        textStyle.fontSize: FontSize.PointValue
                        textStyle.fontSizeValue: 24
                    }
                    Label {
                        text: _weather.current.text != undefined ? _weather.current.text : ""
                        textStyle.base: SystemDefaults.TextStyles.TitleText
                    }
                }
                Container {
                    leftPadding: ui.du(3)
                    verticalAlignment: VerticalAlignment.Center
                    Label {
                        text: _weather.current.feels != undefined ? _weather.current.feels : ""
                        textStyle.base: SystemDefaults.TextStyles.SubtitleText
                    }
                    Label {
                        text: _weather.current.wind != undefined ? _weather.current.wind : ""
                        textStyle.base: SystemDefaults.TextStyles.SubtitleText
                    }
                    Label {
                        text: _weather.current.humidity != undefined ? _weather.current.humidity : ""
                        textStyle.base: SystemDefaults.TextStyles.SubtitleText
                    }
                    Label {
                        text: _weather.current.precip != undefined ? _weather.current.precip : ""
                        textStyle.base: SystemDefaults.TextStyles.SubtitleText
                    }
                }
            }

            // Next 24 hours
            ListView {
                id: hourList
                visible: _weather.hasPlace
                preferredHeight: ui.du(20)
                layout: StackListLayout {
                    orientation: LayoutOrientation.LeftToRight
                }
                dataModel: ArrayDataModel {
                    id: hourModel
                }
                listItemComponents: [
                    ListItemComponent {
                        type: ""
                        Container {
                            leftPadding: ui.du(1)
                            rightPadding: ui.du(1)
                            preferredWidth: ui.du(12)
                            Label {
                                text: ListItemData.time
                                horizontalAlignment: HorizontalAlignment.Center
                                textStyle.base: SystemDefaults.TextStyles.SmallText
                            }
                            ImageView {
                                imageSource: "asset:///images/w_" + ListItemData.icon + ".png"
                                preferredWidth: ui.du(7)
                                preferredHeight: ui.du(7)
                                scalingMethod: ScalingMethod.AspectFit
                                horizontalAlignment: HorizontalAlignment.Center
                            }
                            Label {
                                text: ListItemData.temp
                                horizontalAlignment: HorizontalAlignment.Center
                            }
                            Label {
                                text: ListItemData.precip
                                horizontalAlignment: HorizontalAlignment.Center
                                textStyle.base: SystemDefaults.TextStyles.SmallText
                                textStyle.color: Color.create("#2878e6")
                            }
                        }
                    }
                ]
            }

            Divider {
                visible: _weather.hasPlace
            }

            // 7 days
            ListView {
                id: dayList
                visible: _weather.hasPlace
                layoutProperties: StackLayoutProperties {
                    spaceQuota: 1
                }
                dataModel: ArrayDataModel {
                    id: dayModel
                }
                listItemComponents: [
                    ListItemComponent {
                        type: ""
                        Container {
                            topPadding: ui.du(1)
                            bottomPadding: ui.du(1)
                            layout: StackLayout {
                                orientation: LayoutOrientation.LeftToRight
                            }
                            Label {
                                text: ListItemData.day
                                preferredWidth: ui.du(20)
                                verticalAlignment: VerticalAlignment.Center
                            }
                            ImageView {
                                imageSource: "asset:///images/w_" + ListItemData.icon + ".png"
                                preferredWidth: ui.du(7)
                                preferredHeight: ui.du(7)
                                scalingMethod: ScalingMethod.AspectFit
                                verticalAlignment: VerticalAlignment.Center
                            }
                            Container {
                                leftPadding: ui.du(2)
                                verticalAlignment: VerticalAlignment.Center
                                layoutProperties: StackLayoutProperties {
                                    spaceQuota: 1
                                }
                                Label {
                                    text: ListItemData.max + " / " + ListItemData.min + "  " + ListItemData.text
                                }
                                Label {
                                    text: ListItemData.precip != "" ? ListItemData.precip + "  ·  " + ListItemData.sun : ListItemData.sun
                                    textStyle.base: SystemDefaults.TextStyles.SmallText
                                }
                            }
                        }
                    }
                ]
            }
            Label {
                text: (_weather.current.updated != undefined ? _weather.current.updated + " · " : "") + "Weather data by Open-Meteo.com"
                visible: _weather.hasPlace
                textStyle.base: SystemDefaults.TextStyles.SmallText
            }
        }
    }

    function fillLists() {
        hourModel.clear();
        var h = _weather.hourly;
        for (var i = 0; i < h.length; ++i)
            hourModel.append(h[i]);
        dayModel.clear();
        var d = _weather.daily;
        for (var j = 0; j < d.length; ++j)
            dayModel.append(d[j]);
    }

    onCreationCompleted: {
        _weather.forecastChanged.connect(nav.fillLists);
        nav.fillLists();
    }
}

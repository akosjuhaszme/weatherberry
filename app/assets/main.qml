// SPDX-License-Identifier: MIT
import bb.cascades 1.4

// Layout follows the BB10 factory weather app: a Current tab (5-day strip,
// big temperature, wind left, sunrise/sunset right) and an Hourly tab.
// Swipe left/right to move between your places.
TabbedPane {
    id: app
    showTabsOnActionBar: true
    property int selectedDay: 0

    attachedObjects: [
        ComponentDefinition {
            id: dayCellDefinition
            Container {
                id: cell
                property int index: 0
                property string dayName: ""
                property string range: ""
                property string icon: ""
                layoutProperties: StackLayoutProperties {
                    spaceQuota: 1
                }
                topPadding: ui.du(1)
                Label {
                    text: cell.dayName
                    textStyle.color: Color.White
                    textStyle.base: SystemDefaults.TextStyles.SmallText
                    horizontalAlignment: HorizontalAlignment.Center
                }
                ImageView {
                    imageSource: cell.icon != "" ? "asset:///images/w_" + cell.icon + ".png" : ""
                    preferredWidth: ui.du(6)
                    preferredHeight: ui.du(6)
                    scalingMethod: ScalingMethod.AspectFit
                    horizontalAlignment: HorizontalAlignment.Center
                }
                Label {
                    text: cell.range
                    textStyle.color: Color.White
                    textStyle.base: SystemDefaults.TextStyles.SmallText
                    horizontalAlignment: HorizontalAlignment.Center
                }
                Container {
                    preferredHeight: ui.du(0.6)
                    horizontalAlignment: HorizontalAlignment.Fill
                    background: app.selectedDay == cell.index ? Color.White : Color.Transparent
                }
                gestureHandlers: [
                    TapHandler {
                        onTapped: app.selectedDay = cell.index
                    }
                ]
            }
        },
        ComponentDefinition {
            id: placesPageDefinition
            source: "asset:///PlacesPage.qml"
        },
        ComponentDefinition {
            id: dailyPageDefinition
            source: "asset:///DailyPage.qml"
        },
        ComponentDefinition {
            id: alertsPageDefinition
            source: "asset:///AlertsPage.qml"
        },
        ComponentDefinition {
            id: settingsPageDefinition
            source: "asset:///SettingsPage.qml"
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
            onTriggered: app.push(aboutPageDefinition.createObject())
        }
        settingsAction: SettingsActionItem {
            onTriggered: app.push(settingsPageDefinition.createObject())
        }
        actions: [
            ActionItem {
                title: qsTr("Log")
                onTriggered: app.push(logPageDefinition.createObject())
            }
        ]
    }

    Tab {
        id: currentTab
        title: qsTr("Current")
        imageSource: "asset:///images/ic_current.png"
        NavigationPane {
            id: currentNav
            Page {
                id: currentPage
                // The letters of the phone's own apps. N/P: next and previous place, A: add a place,
                // D: 7 days, W: weather warnings, R: refresh.
                shortcuts: [
                    Shortcut { key: "n"; onTriggered: _weather.stepPlace(1) },
                    Shortcut { key: "p"; onTriggered: _weather.stepPlace(-1) },
                    Shortcut { key: "a"; onTriggered: app.push(placesPageDefinition.createObject()) },
                    Shortcut { key: "d"; onTriggered: if (_weather.hasPlace) app.push(dailyPageDefinition.createObject()) },
                    Shortcut { key: "w"; onTriggered: app.push(alertsPageDefinition.createObject()) },
                    Shortcut { key: "r"; onTriggered: _weather.refresh() }
                ]
                actions: [
                    ActionItem {
                        title: qsTr("Add place")
                        imageSource: "asset:///images/ic_add.png"
                        ActionBar.placement: ActionBarPlacement.InOverflow
                        onTriggered: app.push(placesPageDefinition.createObject())
                    },
                    InvokeActionItem {
                        title: qsTr("Share")
                        ActionBar.placement: ActionBarPlacement.InOverflow
                        query {
                            mimeType: "text/plain"
                            invokeActionId: "bb.action.SHARE"
                        }
                        onTriggered: {
                            data = _weather.shareText();
                        }
                    },
                    ActionItem {
                        title: qsTr("Refresh")
                        imageSource: "asset:///images/ic_refresh.png"
                        ActionBar.placement: ActionBarPlacement.InOverflow
                        enabled: _weather.hasPlace && !_weather.busy
                        onTriggered: _weather.refresh()
                    },
                    ActionItem {
                        title: qsTr("7-day forecast")
                        imageSource: "asset:///images/ic_days.png"
                        ActionBar.placement: ActionBarPlacement.InOverflow
                        enabled: _weather.hasPlace
                        onTriggered: app.push(dailyPageDefinition.createObject())
                    },
                    ActionItem {
                        title: qsTr("Weather warnings")
                        ActionBar.placement: ActionBarPlacement.InOverflow
                        onTriggered: app.push(alertsPageDefinition.createObject())
                    },
                    ActionItem {
                        title: qsTr("Manage places")
                        imageSource: "asset:///images/ic_place.png"
                        ActionBar.placement: ActionBarPlacement.InOverflow
                        onTriggered: app.push(placesPageDefinition.createObject())
                    },
                    ActionItem {
                        title: qsTr("Settings")
                        imageSource: "asset:///images/ic_settings.png"
                        ActionBar.placement: ActionBarPlacement.InOverflow
                        onTriggered: app.push(settingsPageDefinition.createObject())
                    }
                ]
                Container {
                    id: currentRoot
                    background: Color.create("#6e7282")
                    layout: DockLayout {
                    }
                    property real downX: 0
                    property real downY: 0
                    onTouch: app.swipe(event, currentRoot)

                    Container {
                        horizontalAlignment: HorizontalAlignment.Fill
                        verticalAlignment: VerticalAlignment.Fill

                        // Place name + "1/3" + status
                        Container {
                            leftPadding: ui.du(2)
                            rightPadding: ui.du(2)
                            topPadding: ui.du(1.5)
                            layout: StackLayout {
                                orientation: LayoutOrientation.LeftToRight
                            }
                            Label {
                                text: _weather.placeName
                                textStyle.base: SystemDefaults.TextStyles.TitleText
                                textStyle.color: Color.White
                                layoutProperties: StackLayoutProperties {
                                    spaceQuota: 1
                                }
                            }
                            Label {
                                text: _weather.placeCount > 1 ? (_weather.placeIndex + 1) + " / " + _weather.placeCount + "  ‹ ›" : ""
                                textStyle.color: Color.create("#d0d4e0")
                                verticalAlignment: VerticalAlignment.Center
                            }
                            ActivityIndicator {
                                running: _weather.busy
                                visible: _weather.busy
                                preferredWidth: ui.du(5)
                                preferredHeight: ui.du(5)
                                verticalAlignment: VerticalAlignment.Center
                            }
                        }

                        // 5-day strip
                        Container {
                            id: dayStrip
                            visible: _weather.hasPlace
                            topPadding: ui.du(1)
                            layout: StackLayout {
                                orientation: LayoutOrientation.LeftToRight
                            }
                        }

                        // Official warnings: HungaroMet in Hungary, MeteoAlarm elsewhere in Europe
                        Container {
                            visible: _weather.hasPlace && _alerts.available && _alerts.level >= 0
                            horizontalAlignment: HorizontalAlignment.Fill
                            topMargin: ui.du(1)
                            topPadding: ui.du(1)
                            bottomPadding: ui.du(1)
                            leftPadding: ui.du(2)
                            rightPadding: ui.du(2)
                            background: Color.create(app.alertColor(_alerts.level))
                            Label {
                                text: _alerts.barText
                                multiline: true
                                textStyle.color: (_alerts.level == 1 || _alerts.level == 2) ? Color.Black : Color.White
                                textStyle.fontWeight: FontWeight.Bold
                            }
                            Label {
                                text: (_alerts.meteoAlarm ? "EUMETNET – MeteoAlarm" : "HungaroMet Nonprofit Zrt.") + "  ›"
                                textStyle.color: (_alerts.level == 1 || _alerts.level == 2) ? Color.Black : Color.White
                                textStyle.base: SystemDefaults.TextStyles.SmallText
                            }
                            gestureHandlers: [
                                TapHandler {
                                    onTapped: app.push(alertsPageDefinition.createObject())
                                }
                            ]
                        }

                        Label {
                            text: _weather.status
                            visible: _weather.status != ""
                            multiline: true
                            textStyle.color: Color.White
                            horizontalAlignment: HorizontalAlignment.Center
                        }

                        Label {
                            text: _weather.locationNote
                            visible: _weather.locationNote != ""
                            multiline: true
                            textStyle.base: SystemDefaults.TextStyles.SmallText
                            textStyle.color: Color.White
                            horizontalAlignment: HorizontalAlignment.Center
                        }

                        Container {
                            visible: !_weather.hasPlace
                            topPadding: ui.du(6)
                            leftPadding: ui.du(3)
                            rightPadding: ui.du(3)
                            Label {
                                text: qsTr("Add a place, or turn on My location in Settings.")
                                multiline: true
                                textStyle.base: SystemDefaults.TextStyles.TitleText
                                textStyle.color: Color.White
                            }
                            Button {
                                text: qsTr("Add a place")
                                horizontalAlignment: HorizontalAlignment.Fill
                                onClicked: app.push(placesPageDefinition.createObject())
                            }
                        }

                        // Condition text + icon
                        Container {
                            visible: _weather.hasPlace && app.dayInfo("text") != ""
                            topPadding: ui.du(2)
                            horizontalAlignment: HorizontalAlignment.Center
                            ImageView {
                                imageSource: app.dayInfo("icon") != "" ? "asset:///images/w_" + app.dayInfo("icon") + ".png" : ""
                                preferredWidth: ui.du(12)
                                preferredHeight: ui.du(12)
                                scalingMethod: ScalingMethod.AspectFit
                                horizontalAlignment: HorizontalAlignment.Center
                            }
                            Label {
                                text: app.dayInfo("text")
                                textStyle.base: SystemDefaults.TextStyles.TitleText
                                textStyle.color: Color.White
                                horizontalAlignment: HorizontalAlignment.Center
                            }
                        }

                        // Wind | big temperature | sun
                        Container {
                            visible: _weather.hasPlace && app.dayInfo("big") != ""
                            topPadding: ui.du(2)
                            layout: StackLayout {
                                orientation: LayoutOrientation.LeftToRight
                            }
                            Container {
                                layoutProperties: StackLayoutProperties {
                                    spaceQuota: 1
                                }
                                verticalAlignment: VerticalAlignment.Center
                                Label {
                                    text: app.dayInfo("left1")
                                    multiline: true
                                    textStyle.color: Color.White
                                    textStyle.fontWeight: FontWeight.Bold
                                    horizontalAlignment: HorizontalAlignment.Center
                                }
                                Label {
                                    text: app.dayInfo("left2")
                                    multiline: true
                                    textStyle.color: Color.create("#e4e6ee")
                                    textStyle.base: SystemDefaults.TextStyles.SubtitleText
                                    horizontalAlignment: HorizontalAlignment.Center
                                }
                            }
                            Container {
                                layoutProperties: StackLayoutProperties {
                                    spaceQuota: 1.2
                                }
                                Label {
                                    text: app.dayInfo("big")
                                    textStyle.fontSize: FontSize.PointValue
                                    textStyle.fontSizeValue: 30
                                    textStyle.color: Color.White
                                    horizontalAlignment: HorizontalAlignment.Center
                                }
                            }
                            Container {
                                layoutProperties: StackLayoutProperties {
                                    spaceQuota: 1
                                }
                                verticalAlignment: VerticalAlignment.Center
                                Label {
                                    text: qsTr("Sunrise: %1").arg(app.dayInfo("rise"))
                                    textStyle.color: Color.White
                                    textStyle.fontWeight: FontWeight.Bold
                                    horizontalAlignment: HorizontalAlignment.Center
                                }
                                Label {
                                    text: qsTr("Sunset: %1").arg(app.dayInfo("set"))
                                    textStyle.color: Color.White
                                    textStyle.fontWeight: FontWeight.Bold
                                    horizontalAlignment: HorizontalAlignment.Center
                                }
                            }
                        }
                        Label {
                            text: app.dayInfo("sub")
                            visible: text != ""
                            multiline: true
                            textStyle.base: SystemDefaults.TextStyles.TitleText
                            textStyle.color: Color.White
                            horizontalAlignment: HorizontalAlignment.Center
                        }
                        Label {
                            text: app.dayInfo("sub2")
                            visible: text != ""
                            multiline: true
                            textStyle.color: Color.create("#e4e6ee")
                            horizontalAlignment: HorizontalAlignment.Center
                        }
                    }

                    Label {
                        text: (_weather.current.updated != undefined ? _weather.current.updated + " · " : "") + "Weather data by Open-Meteo.com"
                        visible: _weather.hasPlace
                        verticalAlignment: VerticalAlignment.Bottom
                        horizontalAlignment: HorizontalAlignment.Center
                        textStyle.base: SystemDefaults.TextStyles.SmallText
                        textStyle.color: Color.create("#d0d4e0")
                    }
                }
            }
        }
    }

    Tab {
        id: hourlyTab
        title: qsTr("Hourly")
        imageSource: "asset:///images/ic_hourly.png"
        NavigationPane {
            id: hourlyNav
            Page {
                id: hourlyPage
                // The letters of the phone's own apps. N/P: next and previous place, A: add a place,
                // D: 7 days, W: weather warnings, R: refresh.
                shortcuts: [
                    Shortcut { key: "n"; onTriggered: _weather.stepPlace(1) },
                    Shortcut { key: "p"; onTriggered: _weather.stepPlace(-1) },
                    Shortcut { key: "a"; onTriggered: app.push(placesPageDefinition.createObject()) },
                    Shortcut { key: "d"; onTriggered: if (_weather.hasPlace) app.push(dailyPageDefinition.createObject()) },
                    Shortcut { key: "w"; onTriggered: app.push(alertsPageDefinition.createObject()) },
                    Shortcut { key: "r"; onTriggered: _weather.refresh() }
                ]
                actions: [
                    ActionItem {
                        title: qsTr("Add place")
                        imageSource: "asset:///images/ic_add.png"
                        ActionBar.placement: ActionBarPlacement.InOverflow
                        onTriggered: app.push(placesPageDefinition.createObject())
                    },
                    InvokeActionItem {
                        title: qsTr("Share")
                        ActionBar.placement: ActionBarPlacement.InOverflow
                        query {
                            mimeType: "text/plain"
                            invokeActionId: "bb.action.SHARE"
                        }
                        onTriggered: {
                            data = _weather.shareText();
                        }
                    },
                    ActionItem {
                        title: qsTr("Refresh")
                        imageSource: "asset:///images/ic_refresh.png"
                        ActionBar.placement: ActionBarPlacement.InOverflow
                        enabled: _weather.hasPlace && !_weather.busy
                        onTriggered: _weather.refresh()
                    },
                    ActionItem {
                        title: qsTr("7-day forecast")
                        imageSource: "asset:///images/ic_days.png"
                        ActionBar.placement: ActionBarPlacement.InOverflow
                        enabled: _weather.hasPlace
                        onTriggered: app.push(dailyPageDefinition.createObject())
                    },
                    ActionItem {
                        title: qsTr("Manage places")
                        imageSource: "asset:///images/ic_place.png"
                        ActionBar.placement: ActionBarPlacement.InOverflow
                        onTriggered: app.push(placesPageDefinition.createObject())
                    },
                    ActionItem {
                        title: qsTr("Settings")
                        imageSource: "asset:///images/ic_settings.png"
                        ActionBar.placement: ActionBarPlacement.InOverflow
                        onTriggered: app.push(settingsPageDefinition.createObject())
                    }
                ]
                Container {
                    id: hourlyRoot
                    background: Color.create("#6e7282")
                    property real downX: 0
                    property real downY: 0
                    onTouch: app.swipe(event, hourlyRoot)
                    Label {
                        text: _weather.placeName + (_weather.placeCount > 1 ? "   " + (_weather.placeIndex + 1) + " / " + _weather.placeCount : "")
                        textStyle.base: SystemDefaults.TextStyles.TitleText
                        textStyle.color: Color.White
                        horizontalAlignment: HorizontalAlignment.Center
                    }
                    ListView {
                        id: hourList
                        dataModel: ArrayDataModel {
                            id: hourModel
                        }
                        listItemComponents: [
                            ListItemComponent {
                                type: ""
                                Container {
                                    topPadding: ui.du(1.2)
                                    bottomPadding: ui.du(1.2)
                                    leftPadding: ui.du(2)
                                    rightPadding: ui.du(2)
                                    layout: StackLayout {
                                        orientation: LayoutOrientation.LeftToRight
                                    }
                                    Container {
                                        layoutProperties: StackLayoutProperties {
                                            spaceQuota: 1
                                        }
                                        verticalAlignment: VerticalAlignment.Center
                                        Label {
                                            text: ListItemData.time
                                            textStyle.color: Color.White
                                            textStyle.fontWeight: FontWeight.Bold
                                            horizontalAlignment: HorizontalAlignment.Center
                                        }
                                        Label {
                                            text: ListItemData.date
                                            textStyle.color: Color.create("#d0d4e0")
                                            textStyle.base: SystemDefaults.TextStyles.SmallText
                                            horizontalAlignment: HorizontalAlignment.Center
                                        }
                                    }
                                    ImageView {
                                        imageSource: "asset:///images/w_" + ListItemData.icon + ".png"
                                        preferredWidth: ui.du(7)
                                        preferredHeight: ui.du(7)
                                        scalingMethod: ScalingMethod.AspectFit
                                        verticalAlignment: VerticalAlignment.Center
                                    }
                                    Container {
                                        layoutProperties: StackLayoutProperties {
                                            spaceQuota: 1
                                        }
                                        verticalAlignment: VerticalAlignment.Center
                                        Label {
                                            text: ListItemData.temp
                                            textStyle.fontSize: FontSize.Large
                                            textStyle.color: Color.White
                                            horizontalAlignment: HorizontalAlignment.Center
                                        }
                                        Label {
                                            text: ListItemData.precip != "" ? "☂ " + ListItemData.precip : ""
                                            visible: ListItemData.precip != ""
                                            textStyle.base: SystemDefaults.TextStyles.SmallText
                                            textStyle.color: Color.create("#a8d0ff")
                                            horizontalAlignment: HorizontalAlignment.Center
                                        }
                                    }
                                    Container {
                                        layoutProperties: StackLayoutProperties {
                                            spaceQuota: 1
                                        }
                                        verticalAlignment: VerticalAlignment.Center
                                        Label {
                                            text: qsTr("Feels like")
                                            textStyle.color: Color.White
                                            textStyle.fontWeight: FontWeight.Bold
                                            horizontalAlignment: HorizontalAlignment.Center
                                        }
                                        Label {
                                            text: ListItemData.feels
                                            textStyle.color: Color.create("#e4e6ee")
                                            horizontalAlignment: HorizontalAlignment.Center
                                        }
                                    }
                                }
                            }
                        ]
                    }
                }
            }
        }
    }

    // ---- helpers ----

    // HungaroMet's levels: yellow, orange, red; anything else is neutral.
    function alertColor(level) {
        return level == 3 ? "#c8102e" : (level == 2 ? "#ff9a1f" : (level == 1 ? "#ffe03d" : "#3b4a6b"));
    }

    function push(page) {
        activeTab.content.push(page);
    }
    function pop() {
        activeTab.content.pop();
    }

    // Values for the centre of the Current tab: day 0 = now, others = that day.
    function dayInfo(key) {
        var c = _weather.current;
        var d = _weather.daily;
        if (app.selectedDay == 0 || app.selectedDay >= d.length) {
            if (c.temp == undefined)
                return "";
            var today = d.length > 0 ? d[0] : {};
            if (key == "big") return c.tempValue + c.unit;
            if (key == "text") return c.text;
            if (key == "icon") return c.icon;
            if (key == "left1") return c.wind;
            if (key == "left2") return c.humidity + "\n" + c.precip;
            if (key == "rise") return today.rise != undefined ? today.rise : "--";
            if (key == "set") return today.set != undefined ? today.set : "--";
            if (key == "sub") return qsTr("Feels like %1").arg(c.feelsValue);
            if (key == "sub2") return "";
            return "";
        }
        var x = d[app.selectedDay];
        if (key == "big") return x.max;
        if (key == "text") return x.day + " · " + x.text;
        if (key == "icon") return x.icon;
        if (key == "left1") return x.wind;
        if (key == "left2") return x.precip;
        if (key == "rise") return x.rise;
        if (key == "set") return x.set;
        if (key == "sub") return qsTr("Low %1").arg(x.min);
        if (key == "sub2") return "";
        return "";
    }

    function swipe(event, target) {
        if (event.touchType == TouchType.Down) {
            target.downX = event.windowX;
            target.downY = event.windowY;
        } else if (event.touchType == TouchType.Up) {
            var dx = event.windowX - target.downX;
            var dy = event.windowY - target.downY;
            if (Math.abs(dx) > 180 && Math.abs(dx) > 2 * Math.abs(dy)) {
                app.selectedDay = 0;
                _weather.stepPlace(dx < 0 ? 1 : -1);
            }
        }
    }

    function fillLists() {
        hourModel.clear();
        var h = _weather.hourly;
        for (var i = 0; i < h.length; ++i)
            hourModel.append(h[i]);
        // rebuild the 5-day strip
        dayStrip.removeAll();
        var d = _weather.daily;
        if (app.selectedDay >= d.length)
            app.selectedDay = 0;
        for (var j = 0; j < d.length && j < 5; ++j) {
            var cell = dayCellDefinition.createObject();
            cell.index = j;
            cell.dayName = d[j].short;
            cell.range = d[j].max + "/" + d[j].min;
            cell.icon = d[j].icon;
            dayStrip.add(cell);
        }
    }

    onCreationCompleted: {
        _weather.forecastChanged.connect(app.fillLists);
        app.fillLists();
    }
}

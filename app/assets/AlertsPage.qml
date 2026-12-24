// SPDX-License-Identifier: MIT
import bb.cascades 1.4

// Warnings for the shown place. HungaroMet's terms: texts unmodified, source named. MeteoAlarm's
// terms: source, issuing service, time of issue, the link and the disclaimer below, word for word.
Page {
    id: alertsPage
    titleBar: TitleBar {
        title: qsTr("Warnings: %1").arg(_weather.placeName)
    }
    actions: [
        ActionItem {
            title: qsTr("Refresh")
            imageSource: "asset:///images/ic_refresh.png"
            ActionBar.placement: ActionBarPlacement.OnBar
            enabled: _alerts.available && !_alerts.busy
            onTriggered: _alerts.refresh()
        }
    ]
    attachedObjects: [
        ComponentDefinition {
            id: sectionDefinition
            Container {
                id: section
                property string title: ""
                property string body: ""
                property int level: -1
                horizontalAlignment: HorizontalAlignment.Fill
                bottomPadding: ui.du(2)
                Container {
                    visible: section.level >= 0
                    preferredHeight: ui.du(1.5)
                    horizontalAlignment: HorizontalAlignment.Fill
                    background: Color.create(alertsPage.barColor(section.level))
                }
                Header {
                    title: section.title
                }
                Container {
                    leftPadding: ui.du(2)
                    rightPadding: ui.du(2)
                    topPadding: ui.du(1)
                    Label {
                        text: section.body
                        multiline: true
                    }
                }
            }
        },
        Invocation {
            id: metInvoke
            query: InvokeQuery {
                uri: "https://www.met.hu/idojaras/veszelyjelzes/"
                invokeTargetId: "sys.browser"
            }
        },
        Invocation {
            id: meteoAlarmInvoke
            query: InvokeQuery {
                uri: "https://www.meteoalarm.org"
                invokeTargetId: "sys.browser"
            }
        }
    ]
    ScrollView {
        Container {
            Container {
                visible: _alerts.reason != ""
                leftPadding: ui.du(2)
                rightPadding: ui.du(2)
                topPadding: ui.du(2)
                bottomPadding: ui.du(2)
                Label {
                    text: _alerts.reason
                    multiline: true
                }
            }
            Container {
                id: sectionList
            }
            Container {
                leftPadding: ui.du(2)
                rightPadding: ui.du(2)
                bottomPadding: ui.du(3)
                Label {
                    text: _alerts.checkedText
                    visible: _alerts.checkedText != ""
                    multiline: true
                    textStyle.base: SystemDefaults.TextStyles.SmallText
                }
                Label {
                    text: _alerts.areaText
                    visible: _alerts.areaText != ""
                    multiline: true
                    textStyle.base: SystemDefaults.TextStyles.SmallText
                }
                Label {
                    text: "Database: Meteorological Database, HungaroMet Nonprofit Zrt."
                    visible: _alerts.available && !_alerts.meteoAlarm
                    multiline: true
                    textStyle.base: SystemDefaults.TextStyles.SmallText
                }
                Label {
                    text: "Source: EUMETNET – MeteoAlarm, www.meteoalarm.org"
                    visible: _alerts.meteoAlarm
                    multiline: true
                    textStyle.base: SystemDefaults.TextStyles.SmallText
                }
                Label {
                    text: "Time delays between this website and the www.meteoalarm.org website are possible. For the most up-to-date awareness information as published by the participating National Meteorological and Hydrological Services, please refer to www.meteoalarm.org."
                    visible: _alerts.meteoAlarm
                    multiline: true
                    textStyle.base: SystemDefaults.TextStyles.SmallText
                }
                Label {
                    text: qsTr("WeatherBerry checks every few minutes while it is open and can be late or offline. Do not rely on it alone for your safety.")
                    multiline: true
                    textStyle.base: SystemDefaults.TextStyles.SmallText
                }
                Button {
                    text: qsTr("Open met.hu")
                    visible: _alerts.available && !_alerts.meteoAlarm
                    horizontalAlignment: HorizontalAlignment.Fill
                    onClicked: metInvoke.trigger("bb.action.OPEN")
                }
                Button {
                    text: qsTr("Open www.meteoalarm.org")
                    visible: _alerts.meteoAlarm
                    horizontalAlignment: HorizontalAlignment.Fill
                    onClicked: meteoAlarmInvoke.trigger("bb.action.OPEN")
                }
            }
        }
    }

    function barColor(level) {
        return level == 3 ? "#c8102e" : (level == 2 ? "#ff9a1f" : (level == 1 ? "#ffe03d" : "#3b4a6b"));
    }
    function fill() {
        sectionList.removeAll();
        var s = _alerts.sections;
        for (var i = 0; i < s.length; ++i) {
            var c = sectionDefinition.createObject();
            c.title = s[i].title;
            c.body = s[i].body;
            c.level = s[i].level;
            sectionList.add(c);
        }
    }
    onCreationCompleted: {
        _alerts.changed.connect(alertsPage.fill);
        alertsPage.fill();
    }
}

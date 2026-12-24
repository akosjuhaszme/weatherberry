// SPDX-License-Identifier: MIT
import bb.cascades 1.4

Page {
    id: dailyPage
    titleBar: TitleBar {
        title: qsTr("7 days: %1").arg(_weather.placeName)
    }
    Container {
        ListView {
            dataModel: ArrayDataModel {
                id: dayModel
            }
            listItemComponents: [
                ListItemComponent {
                    type: ""
                    Container {
                        topPadding: ui.du(1)
                        bottomPadding: ui.du(1)
                        leftPadding: ui.du(2)
                        rightPadding: ui.du(2)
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
                            Label {
                                text: ListItemData.wind
                                textStyle.base: SystemDefaults.TextStyles.SmallText
                            }
                        }
                    }
                }
            ]
        }
        Label {
            text: "Weather data by Open-Meteo.com"
            textStyle.base: SystemDefaults.TextStyles.SmallText
            horizontalAlignment: HorizontalAlignment.Center
        }
    }
    function fill() {
        dayModel.clear();
        var d = _weather.daily;
        for (var j = 0; j < d.length; ++j)
            dayModel.append(d[j]);
    }
    onCreationCompleted: {
        _weather.forecastChanged.connect(dailyPage.fill);
        dailyPage.fill();
    }
}

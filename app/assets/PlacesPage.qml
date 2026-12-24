// SPDX-License-Identifier: MIT
import bb.cascades 1.4

Page {
    id: placesPage
    titleBar: TitleBar {
        title: qsTr("Places")
    }
    Container {
        leftPadding: ui.du(2)
        rightPadding: ui.du(2)
        topPadding: ui.du(2)
        Container {
            layout: StackLayout {
                orientation: LayoutOrientation.LeftToRight
            }
            TextField {
                id: searchField
                hintText: qsTr("City or town")
                input.submitKey: SubmitKey.Search
                input.onSubmitted: _weather.search(searchField.text)
                layoutProperties: StackLayoutProperties {
                    spaceQuota: 1
                }
            }
            Button {
                text: qsTr("Search")
                preferredWidth: ui.du(18)
                enabled: !_weather.busy
                onClicked: _weather.search(searchField.text)
            }
        }
        Container {
            topPadding: ui.du(1)
            layout: StackLayout {
                orientation: LayoutOrientation.LeftToRight
            }
            Label {
                text: qsTr("My location (phone position)")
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
            text: _weather.status
            visible: _weather.status != ""
            multiline: true
        }
        Header {
            title: qsTr("Search results: tap to add")
            visible: _weather.searchResults.length > 0
        }
        ListView {
            id: resultList
            visible: _weather.searchResults.length > 0
            preferredHeight: ui.du(40)
            dataModel: ArrayDataModel {
                id: resultModel
            }
            listItemComponents: [
                ListItemComponent {
                    type: ""
                    StandardListItem {
                        title: ListItemData.name
                        description: ListItemData.detail
                        status: ListItemData.people
                    }
                }
            ]
            onTriggered: {
                _weather.addSearchResult(indexPath[0]);
                searchField.text = "";
                app.pop();
            }
        }
        Header {
            title: qsTr("Saved places: tap to show, hold to remove")
            visible: _weather.places.length > 0
        }
        ListView {
            id: placeList
            dataModel: ArrayDataModel {
                id: placeModel
            }
            listItemComponents: [
                ListItemComponent {
                    type: ""
                    StandardListItem {
                        id: placeItem
                        title: ListItemData.name
                        description: ListItemData.detail
                        status: ListItemData.current ? "✓" : ""
                        contextActions: [
                            ActionSet {
                                DeleteActionItem {
                                    title: qsTr("Remove")
                                    onTriggered: placeItem.ListItem.view.removeAt(placeItem.ListItem.indexPath[0])
                                }
                            }
                        ]
                    }
                }
            ]
            function removeAt(i) {
                _weather.removePlace(i);
            }
            onTriggered: {
                _weather.selectPlace(indexPath[0]);
                app.pop();
            }
        }
    }

    function fillResults() {
        resultModel.clear();
        var r = _weather.searchResults;
        for (var i = 0; i < r.length; ++i)
            resultModel.append(r[i]);
    }
    function fillPlaces() {
        placeModel.clear();
        var p = _weather.places;
        for (var i = 0; i < p.length; ++i)
            placeModel.append(p[i]);
    }
    onCreationCompleted: {
        _weather.searchChanged.connect(placesPage.fillResults);
        _weather.placesChanged.connect(placesPage.fillPlaces);
        placesPage.fillResults();
        placesPage.fillPlaces();
    }
}

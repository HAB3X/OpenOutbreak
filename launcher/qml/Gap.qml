import QtQuick

Item {
    property real size: 1.4
    width: 1
    height: size * (App.low ? 0.65 : 1) * App.em
}

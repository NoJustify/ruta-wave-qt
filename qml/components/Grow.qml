import QtQml.Models

// A model of `target` blank rows. Unlike a plain number it keeps the delegates it already has.
ListModel {
    property int target: 0
    onTargetChanged: {
        while (count < target) append({ blank: true });
        if (count > target) remove(target, count - target);
    }
}

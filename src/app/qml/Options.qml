pragma Singleton

import QtQuick
import org.appstore.core

/** What is chosen in "Settings". Main.qml takes it to where it is needed. */
QtObject {
    id: options

    property string theme: Settings.value("Theme", "system")
    /** Install for all the accounts of the computer. */
    property bool everyone: Settings.value("Everyone", false)

    /** @param name of one of these properties */
    function set(name: string, value: var) {
        options[name] = value;
        Settings.setValue(name.charAt(0).toUpperCase() + name.slice(1), value);
    }
}

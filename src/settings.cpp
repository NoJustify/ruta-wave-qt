#include "settings.h"

#include <QJSEngine>
#include <QMetaProperty>
#include <QSettings>

static QString storedAs(const QMetaProperty &property) { return QStringLiteral("app/") + QLatin1String(property.name()); }

Settings::Settings(QObject *parent)
    : QObject(parent)
{
    s_instance = this;
    const QSettings stored;
    for (int i = staticMetaObject.propertyOffset(); i < staticMetaObject.propertyCount(); ++i) {
        const QMetaProperty property = staticMetaObject.property(i);
        if (const QVariant value = stored.value(storedAs(property)); value.isValid())
            property.write(this, value); // the INI file keeps booleans as text; write() converts
    }
    connect(this, &Settings::changed, this, &Settings::save);
}

Settings *Settings::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

void Settings::save() const
{
    QSettings stored;
    for (int i = staticMetaObject.propertyOffset(); i < staticMetaObject.propertyCount(); ++i) {
        const QMetaProperty property = staticMetaObject.property(i);
        const QVariant value = property.read(this);
        if (stored.value(storedAs(property)) != value)
            stored.setValue(storedAs(property), value);
    }
}

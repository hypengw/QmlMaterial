#include "control_accessibility_p.hpp"
#include "qml_material/control/slider.hpp"
#include "qml_material/control/number_input.hpp"
#include "qml_material/control/color_input.hpp"
#include "qml_material/control/check_box.hpp"
#include "qml_material/control/menu.hpp"
#include "qml_material/control/navigation_control.hpp"
#include "qml_material/control/radio_button.hpp"
#include "qml_material/control/switch.hpp"
#include "qml_material/control/tab_button.hpp"
#include "qml_material/control/tool_tip.hpp"
#include <QAccessible>
#include <QCoreApplication>
#include <QtQuick/private/qaccessiblequickitem_p.h>
#include <QtQuick/private/qquickaccessibleattached_p.h>
#include <algorithm>

namespace qml_material::detail
{
#if QT_CONFIG(accessibility)
namespace
{
class ValueAccessible : public QAccessibleQuickItem {
public:
    explicit ValueAccessible(QQuickItem* item): QAccessibleQuickItem(item) {}
    QAccessible::Role role() const override {
        const auto configured = QAccessibleQuickItem::role();
        return configured != QAccessible::NoRole    ? configured
               : qobject_cast<NumberInput*>(item()) ? QAccessible::SpinBox
                                                    : QAccessible::Slider;
    }
    QVariant currentValue() const override {
        if (auto* wheel = qobject_cast<ColorWheel*>(item())) return wheel->hue();
        return QAccessibleQuickItem::currentValue();
    }
    void setCurrentValue(const QVariant& value) override {
        bool       valid  = false;
        const auto number = value.toDouble(&valid);
        if (! valid) return;
        if (auto* slider = qobject_cast<Slider*>(item()))
            slider->requestValue(number);
        else if (auto* spin = qobject_cast<NumberInput*>(item()))
            spin->requestValue(number);
        else if (auto* wheel = qobject_cast<ColorWheel*>(item()))
            wheel->requestHue(number);
    }
    QVariant minimumValue() const override {
        if (auto* slider = qobject_cast<Slider*>(item()))
            return std::min(slider->from(), slider->to());
        if (auto* spin = qobject_cast<NumberInput*>(item()))
            return std::min(spin->from(), spin->to());
        return 0;
    }
    QVariant maximumValue() const override {
        if (auto* slider = qobject_cast<Slider*>(item()))
            return std::max(slider->from(), slider->to());
        if (auto* spin = qobject_cast<NumberInput*>(item()))
            return std::max(spin->from(), spin->to());
        return 1;
    }
    QVariant minimumStepSize() const override {
        if (auto* slider = qobject_cast<Slider*>(item())) return slider->stepSize();
        if (auto* spin = qobject_cast<NumberInput*>(item())) return spin->step();
        return 1.0 / 360;
    }
    void doAction(const QString& action) override {
        const bool increase = action == QAccessibleActionInterface::increaseAction();
        const bool decrease = action == QAccessibleActionInterface::decreaseAction();
        if (! increase && ! decrease) {
            QAccessibleQuickItem::doAction(action);
            return;
        }
        if (auto* attached = QQuickAccessibleAttached::attachedProperties(item());
            attached && attached->doAction(action))
            return;
        if (auto* slider = qobject_cast<Slider*>(item())) {
            if (increase)
                slider->increase();
            else
                slider->decrease();
        } else if (auto* spin = qobject_cast<NumberInput*>(item())) {
            if (increase)
                spin->increase();
            else
                spin->decrease();
        } else if (auto* wheel = qobject_cast<ColorWheel*>(item()))
            wheel->requestHue(wheel->hue() + (increase ? 1 : -1) / 360.0);
    }
};
// What AbstractButton gave for free: a role, its text as the name and the press action.
class ButtonAccessible : public QAccessibleQuickItem {
public:
    explicit ButtonAccessible(ButtonControl* item): QAccessibleQuickItem(item) {}
    ButtonControl*    button() const { return static_cast<ButtonControl*>(item()); }
    QAccessible::Role role() const override {
        if (auto* attached = QQuickAccessibleAttached::attachedProperties(item());
            attached && attached->role() != QAccessible::NoRole)
            return attached->role();
        auto* b = button();
        if (dynamic_cast<MenuEntry*>(b)) return QAccessible::MenuItem;
        if (qobject_cast<CheckBox*>(b)) return QAccessible::CheckBox;
        if (qobject_cast<Switch*>(b)) {
#    if QT_VERSION >= QT_VERSION_CHECK(6, 11, 0)
            return QAccessible::Switch;
#    else
            return QAccessible::CheckBox;
#    endif
        }
        if (qobject_cast<RadioButton*>(b)) return QAccessible::RadioButton;
        if (qobject_cast<NavigationItem*>(b) || qobject_cast<TabButton*>(b))
            return QAccessible::PageTab;
        return QAccessible::Button;
    }
    QAccessible::State state() const override {
        auto state = QAccessibleQuickItem::state();
        if (auto* box = qobject_cast<CheckBox*>(button())) {
            state.checkable       = true;
            state.checked         = box->checkState() != Qt::Unchecked;
            state.checkStateMixed = box->checkState() == Qt::PartiallyChecked;
        } else if (auto* toggle = qobject_cast<ToggleButton*>(button())) {
            state.checkable = true;
            state.checked   = toggle->isChecked();
        } else if (auto* selection = qobject_cast<SelectionButton*>(button())) {
            if (role() == QAccessible::PageTab) {
                state.selectable = true;
                state.selected   = selection->isSelected();
            } else {
                state.checkable = true;
                state.checked   = selection->isSelected();
            }
        }
        return state;
    }
    QString text(QAccessible::Text type) const override {
        auto text = QAccessibleQuickItem::text(type);
        if (type != QAccessible::Name || ! text.isEmpty()) return text;
        text = button()->text();
        if (text.isEmpty()) {
            // icon-only buttons usually carry their label in a tooltip
            if (auto* tip = qobject_cast<ToolTipAttached*>(
                    qmlAttachedPropertiesObject<ToolTip>(item(), false)))
                text = tip->text();
        }
        return text;
    }
    QStringList actionNames() const override {
        auto actions = QAccessibleQuickItem::actionNames();
        if (! actions.contains(QAccessibleActionInterface::pressAction()))
            actions.prepend(QAccessibleActionInterface::pressAction());
        return actions;
    }
    void doAction(const QString& action) override {
        const bool press = action == QAccessibleActionInterface::pressAction() ||
                           action == QAccessibleActionInterface::toggleAction();
        if (! press) {
            QAccessibleQuickItem::doAction(action);
            return;
        }
        if (auto* attached = QQuickAccessibleAttached::attachedProperties(item());
            attached && attached->doAction(action))
            return;
        button()->click();
    }
};
QAccessibleInterface* factory(const QString&, QObject* object) {
    if (auto* item = qobject_cast<QQuickItem*>(object);
        item && (qobject_cast<Slider*>(item) || qobject_cast<NumberInput*>(item) ||
                 qobject_cast<ColorWheel*>(item)))
        return new ValueAccessible(item);
    if (auto* button = qobject_cast<ButtonControl*>(object)) return new ButtonAccessible(button);
    return nullptr;
}
bool installed = false;
void removeFactory() {
    QAccessible::removeFactory(factory);
    installed = false;
}
} // namespace
#endif
void ensureControlAccessibility() {
#if QT_CONFIG(accessibility)
    if (installed) return;
    installed = true;
    QAccessible::installFactory(factory);
    qAddPostRoutine(removeFactory);
#endif
}
void notifyAccessibleValue(QQuickItem* item, const QVariant& value) {
#if QT_CONFIG(accessibility)
    if (! QAccessible::isActive()) return;
    QAccessibleValueChangeEvent event(item, value);
    QAccessible::updateAccessibility(&event);
#else
    Q_UNUSED(item);
    Q_UNUSED(value);
#endif
}
} // namespace qml_material::detail

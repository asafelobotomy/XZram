// uq-wheel 1.0.0 (see uqwheel.h)
#include "uqwheel.h"

#include <QAbstractSlider>
#include <QAbstractSpinBox>
#include <QApplication>
#include <QComboBox>
#include <QEvent>
#include <QScrollBar>
#include <QTabBar>
#include <QVariant>
#include <QWidget>

namespace uqwheel {
namespace {

bool holdsValue(const QWidget *w)
{
    const bool kind = qobject_cast<const QComboBox *>(w) || qobject_cast<const QAbstractSpinBox *>(w)
        || qobject_cast<const QTabBar *>(w)
        || (qobject_cast<const QAbstractSlider *>(w) && !qobject_cast<const QScrollBar *>(w));
    return kind && !w->property("uqWheelChanges").toBool();
}

class WidgetGuard : public QObject
{
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() != QEvent::Wheel || !watched->isWidgetType())
            return false;
        if (!holdsValue(static_cast<QWidget *>(watched)))
            return false;
        // Filtered and not accepted: QApplication offers the wheel to the parent next, so the
        // scroll area the control sits in scrolls.
        event->ignore();
        return true;
    }
};

} // namespace

void guardWidgets()
{
    QCoreApplication *app = QCoreApplication::instance();
    if (!app || app->property("uqWheelWidgetGuard").toBool())
        return;
    app->setProperty("uqWheelWidgetGuard", true);
    app->installEventFilter(new WidgetGuard(app));
}

} // namespace uqwheel

void uqwheel_guard_widgets(void)
{
    uqwheel::guardWidgets();
}

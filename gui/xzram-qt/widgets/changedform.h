#ifndef CHANGEDFORM_H
#define CHANGEDFORM_H

#include <QGroupBox>
#include <QList>
#include <functional>

class QFormLayout;
class QToolButton;

// A titled form whose settings are marked while they aren't at their default, the way uQ
// Settings marks its own: the row is tinted with a bar at its left edge, and a small button says
// what the default is and puts it back. uQ's one switch for all apps ("Highlight changed
// settings") turns the marks off.
class ChangedForm : public QGroupBox {
    Q_OBJECT

public:
    explicit ChangedForm(const QString &title, QWidget *parent = nullptr);

    QFormLayout *form() const { return m_form; }

    // Add a row. `changed` says whether the setting differs from its default, `defaultText` is
    // the default in words, and `putBack` sets it.
    void addSetting(const QString &label, QWidget *control, std::function<bool()> changed,
                    const QString &defaultText, std::function<void()> putBack);

    // Look at every row again; call it after any of the controls changed.
    void refresh();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    struct Row {
        QWidget *field;
        QToolButton *button;
        std::function<bool()> changed;
    };

    QFormLayout *m_form;
    QList<Row> m_rows;
};

#endif

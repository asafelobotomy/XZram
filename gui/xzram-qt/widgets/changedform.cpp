#include "changedform.h"
#include "uqtheme.h"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QToolButton>

ChangedForm::ChangedForm(const QString &title, QWidget *parent)
    : QGroupBox(title, parent), m_form(new QFormLayout(this)) {
    if (UqTheme *theme = UqTheme::instance()) {
        connect(theme, &UqTheme::changed, this, &ChangedForm::refresh);
    }
}

void ChangedForm::addSetting(const QString &label, QWidget *control, std::function<bool()> changed,
                             const QString &defaultText, std::function<void()> putBack) {
    auto *field = new QWidget(this);
    auto *layout = new QHBoxLayout(field);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(control, 1);

    auto *button = new QToolButton(field);
    button->setAutoRaise(true);
    button->setText(QStringLiteral("↺"));
    button->setAccessibleName(tr("Put back the default: %1").arg(label));
    button->setToolTip(tr("Changed from the default (%1). Click to put it back.").arg(defaultText));
    // Its room is kept while it is hidden, so the controls don't move.
    QSizePolicy policy = button->sizePolicy();
    policy.setRetainSizeWhenHidden(true);
    button->setSizePolicy(policy);
    button->hide();
    layout->addWidget(button);
    connect(button, &QToolButton::clicked, this, [this, putBack = std::move(putBack)] {
        putBack();
        refresh();
    });

    m_form->addRow(label, field);
    if (auto *name = qobject_cast<QLabel *>(m_form->labelForField(field))) {
        name->setBuddy(control);
    }
    // Screen readers get no name for a spin box from its label alone.
    if (control->accessibleName().isEmpty()) {
        control->setAccessibleName(label);
    }
    m_rows.append({field, button, std::move(changed)});
}

void ChangedForm::refresh() {
    const bool marking = !UqTheme::instance() || UqTheme::instance()->highlightChanged();
    for (const Row &row : std::as_const(m_rows)) {
        row.button->setVisible(marking && row.changed());
    }
    update();
}

void ChangedForm::paintEvent(QPaintEvent *event) {
    QGroupBox::paintEvent(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    const QColor accent = UqTheme::instance() ? UqTheme::instance()->color(QStringLiteral("accent"))
                                              : palette().color(QPalette::Highlight);
    QColor tint = accent;
    tint.setAlphaF(0.12f);
    for (const Row &row : std::as_const(m_rows)) {
        if (row.button->isHidden()) {
            continue;
        }
        QRect area = row.field->geometry();
        if (const QWidget *name = m_form->labelForField(row.field)) {
            area = area.united(name->geometry());
        }
        area.adjust(-6, -2, 4, 2);
        painter.setBrush(tint);
        painter.drawRoundedRect(area, 4, 4);
        painter.setBrush(accent);
        painter.drawRoundedRect(QRect(area.left(), area.top() + 2, 3, area.height() - 4), 1.5, 1.5);
    }
}

#pragma once
#include <qwidget.h>

class ProfilePreviewWidget :
    public QWidget
{
public:
    explicit ProfilePreviewWidget(const QPolygonF& profile, QWidget* parent = nullptr);
    QSize sizeHint() const override { return QSize(180, 110); }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QPolygonF m_profile;
};


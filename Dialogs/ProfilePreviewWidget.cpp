#include "pch.h"
#include "ProfilePreviewWidget.h"
#include <QPainter>
#include <QPainterPath>
#include <QTransform>

//АЛЬТЕРНАТИВА
//static const qreal kCircleToProfile = 1.3;
//
//void ProfilePreviewWidget::paintEvent(QPaintEvent*)
//{
//    const QRectF bb = m_profile.boundingRect();
//    if (m_profile.size() < 3 || bb.width() <= 0 || bb.height() <= 0)
//        return;
//
//    QPainter p(this);
//    p.setRenderHint(QPainter::Antialiasing, true);
//
//    const QColor accent(0x00, 0xd5, 0xd6);
//    const QColor gray(0x8a, 0x8a, 0x96);
//
//    const QRectF area = QRectF(rect()).adjusted(10, 10, -10, -10);
//
//    // «Мир»: центр окружности в (0,0), профиль занимает x от R до R + bb.width()
//    const qreal R = bb.width() * kCircleToProfile;
//    const qreal worldW = 2 * R + bb.width();           // x от -R до R + w
//    const qreal worldH = qMax(2 * R, bb.height());
//    const qreal s = qMin(area.width() / worldW, area.height() / worldH);
//
//    // мир -> экран (Y вверх, сцена по центру области)
//    auto toScreen = [&](const QPointF& w) {
//        return QPointF(area.center().x() + (w.x() - bb.width() / 2) * s,
//            area.center().y() - w.y() * s);
//        };
//
//    // окружность
//    p.setPen(QPen(gray, 1.4));
//    p.setBrush(Qt::NoBrush);
//    p.drawEllipse(toScreen(QPointF(0, 0)), R * s, R * s);
//
//    // радиус до точки касания
//    p.setPen(QPen(gray, 1.0, Qt::DashLine));
//    p.drawLine(toScreen(QPointF(0, 0)), toScreen(QPointF(R, 0)));
//
//    // профиль: самая «внутренняя» точка (bb.left) ложится на окружность в (R, 0)
//    QPolygonF poly;
//    for (const QPointF& pt : m_profile)
//        poly << toScreen(QPointF(R + (pt.x() - bb.left()), pt.y() - bb.center().y()));
//
//    p.setPen(QPen(accent, 1.6));
//    p.setBrush(QColor(0x00, 0xd5, 0xd6, 70));
//    p.drawPolygon(poly);
//}

ProfilePreviewWidget::ProfilePreviewWidget(const QPolygonF& profile, QWidget* parent)
    : QWidget(parent), m_profile(profile)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);   // клики уходят карточке-кнопке
}

void ProfilePreviewWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QColor accent(0x00, 0xd5, 0xd6);
    const QColor gray(0x8a, 0x8a, 0x96);

    const QRectF area = QRectF(rect()).adjusted(8, 8, -8, -8);
    const qreal gap = 16;

    const qreal side = qMin(area.height(), area.width() * 0.42);
    const QRectF outer(area.left(), area.center().y() - side / 2, side, side);
    const qreal inset = side * 0.16;                 
    const QRectF inner = outer.adjusted(inset, inset, -inset, -inset);

    QPainterPath ring;
    ring.setFillRule(Qt::OddEvenFill);
    ring.addEllipse(outer);
    ring.addEllipse(inner);
    p.fillPath(ring, QColor(255, 255, 255, 25));
    p.setPen(QPen(gray, 1.2));
    p.drawPath(ring);

    const qreal cy = outer.center().y();
    p.setPen(QPen(accent, 2.0));
    p.drawLine(QPointF(inner.right(), cy), QPointF(outer.right(), cy));

    const QRectF pArea(outer.right() + gap, area.top(),
        area.right() - outer.right() - gap, area.height());
    const QRectF bb = m_profile.boundingRect();
    if (m_profile.size() < 3 || bb.width() <= 0 || bb.height() <= 0 || pArea.width() <= 0)
        return;

    const qreal s = qMin(pArea.width() / bb.width(), pArea.height() / bb.height());
    QTransform t;
    t.translate(pArea.center().x(), pArea.center().y());
    t.scale(s, -s);                                   
    t.translate(-bb.center().x(), -bb.center().y());
    const QPolygonF poly = t.map(m_profile);

    p.setPen(QPen(accent, 1.0, Qt::DashLine));
    p.drawLine(QPointF(outer.right(), cy), QPointF(poly.boundingRect().left() - 4, cy));

    p.setPen(QPen(accent, 1.6));
    p.setBrush(QColor(0x00, 0xd5, 0xd6, 70));
    p.drawPolygon(poly);
}
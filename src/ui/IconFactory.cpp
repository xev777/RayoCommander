// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/IconFactory.h"

#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

#include <cmath>

namespace rc::ui {

namespace {

// All drawing happens on a 24 x 24 grid; the painter is scaled to the pixmap.

void polyline(QPainter& p, std::initializer_list<QPointF> points) {
    QPainterPath path;
    bool first = true;
    for (const QPointF& pt : points) {
        if (first)
            path.moveTo(pt);
        else
            path.lineTo(pt);
        first = false;
    }
    p.drawPath(path);
}

void arrowHead(QPainter& p, QPointF tip, QPointF a, QPointF b) {
    polyline(p, {a, tip, b});
}

void folderShape(QPainter& p, double x, double y, double w, double h) {
    QPainterPath path;
    path.moveTo(x, y + 2);
    path.lineTo(x + w * 0.38, y + 2);
    path.lineTo(x + w * 0.5, y + 4.5);
    path.lineTo(x + w, y + 4.5);
    path.lineTo(x + w, y + h);
    path.lineTo(x, y + h);
    path.closeSubpath();
    p.drawPath(path);
}

void draw(QPainter& p, Icon icon, const QColor& color) {
    QPen pen(color, 1.9, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    const QBrush solid(color);

    switch (icon) {
    case Icon::Back:
        polyline(p, {{19, 12}, {5, 12}});
        arrowHead(p, {5, 12}, {11, 6}, {11, 18});
        break;
    case Icon::Forward:
        polyline(p, {{5, 12}, {19, 12}});
        arrowHead(p, {19, 12}, {13, 6}, {13, 18});
        break;
    case Icon::Up:
        polyline(p, {{12, 19}, {12, 5}});
        arrowHead(p, {12, 5}, {6, 11}, {18, 11});
        break;
    case Icon::Refresh: {
        QPainterPath arc;
        arc.arcMoveTo(QRectF(5, 5, 14, 14), 40);
        arc.arcTo(QRectF(5, 5, 14, 14), 40, 270);
        p.drawPath(arc);
        polyline(p, {{19.5, 3.5}, {19, 8.5}, {14, 8}});
        break;
    }
    case Icon::View: // an eye
    {
        QPainterPath eye;
        eye.moveTo(2, 12);
        eye.quadTo(12, 2.5, 22, 12);
        eye.quadTo(12, 21.5, 2, 12);
        p.drawPath(eye);
        p.drawEllipse(QPointF(12, 12), 3.2, 3.2);
        break;
    }
    case Icon::Edit:
        polyline(p, {{4, 20}, {5, 15}, {16, 4}, {20, 8}, {9, 19}, {4, 20}});
        polyline(p, {{13.5, 6.5}, {17.5, 10.5}});
        break;
    case Icon::Copy:
        p.drawRoundedRect(QRectF(8.5, 3, 12, 14), 2, 2);
        p.drawRoundedRect(QRectF(3.5, 7, 12, 14), 2, 2);
        break;
    case Icon::Move:
        p.drawRoundedRect(QRectF(3, 5, 9, 14), 2, 2);
        polyline(p, {{12, 12}, {21, 12}});
        arrowHead(p, {21, 12}, {16.5, 7.5}, {16.5, 16.5});
        break;
    case Icon::Paste:
        p.drawRoundedRect(QRectF(4.5, 5, 15, 16), 2, 2);
        p.drawRoundedRect(QRectF(8.5, 2.5, 7, 5), 1.5, 1.5);
        polyline(p, {{8, 12}, {16, 12}});
        polyline(p, {{8, 16}, {14, 16}});
        break;
    case Icon::Undo: {
        QPainterPath curve;
        curve.moveTo(4.5, 9);
        curve.cubicTo(11, 5, 20, 8, 19.5, 16);
        p.drawPath(curve);
        arrowHead(p, {4.5, 9}, {4.5, 3.5}, {10, 9.5});
        break;
    }
    case Icon::Redo: {
        QPainterPath curve;
        curve.moveTo(19.5, 9);
        curve.cubicTo(13, 5, 4, 8, 4.5, 16);
        p.drawPath(curve);
        arrowHead(p, {19.5, 9}, {19.5, 3.5}, {14, 9.5});
        break;
    }
    case Icon::NewFolder:
        folderShape(p, 3, 4, 18, 15);
        polyline(p, {{12, 11}, {12, 17}});
        polyline(p, {{9, 14}, {15, 14}});
        break;
    case Icon::Delete:
        polyline(p, {{4, 7}, {20, 7}});
        polyline(p, {{9, 7}, {9, 4}, {15, 4}, {15, 7}});
        polyline(p, {{6, 7}, {7, 20}, {17, 20}, {18, 7}});
        polyline(p, {{10.5, 11}, {10.5, 16.5}});
        polyline(p, {{13.5, 11}, {13.5, 16.5}});
        break;
    case Icon::Rename:
        polyline(p, {{3, 18}, {3, 21}, {21, 21}, {21, 18}});
        polyline(p, {{12, 17}, {12, 4}});
        polyline(p, {{8, 4}, {16, 4}});
        polyline(p, {{8, 17}, {16, 17}});
        break;
    case Icon::Properties:
        p.drawEllipse(QPointF(12, 12), 9, 9);
        polyline(p, {{12, 11}, {12, 17}});
        p.setBrush(solid);
        p.drawEllipse(QPointF(12, 7.6), 0.6, 0.6);
        break;
    case Icon::Search:
        p.drawEllipse(QPointF(10, 10), 6, 6);
        polyline(p, {{14.5, 14.5}, {20.5, 20.5}});
        break;
    case Icon::Bookmarks: {
        QPainterPath star;
        for (int i = 0; i < 10; ++i) {
            const double r = i % 2 == 0 ? 9.5 : 4.0;
            const double a = (-90 + i * 36) * M_PI / 180.0;
            const QPointF pt(12 + r * std::cos(a), 12.6 + r * std::sin(a));
            if (i == 0)
                star.moveTo(pt);
            else
                star.lineTo(pt);
        }
        star.closeSubpath();
        p.drawPath(star);
        break;
    }
    case Icon::Disk:
        polyline(p, {{5, 13}, {7.5, 5}, {16.5, 5}, {19, 13}});
        p.drawRoundedRect(QRectF(3, 13, 18, 7), 2, 2);
        polyline(p, {{6.5, 16.5}, {12, 16.5}});
        p.setBrush(solid);
        p.drawEllipse(QPointF(17, 16.5), 0.7, 0.7);
        break;
    case Icon::Terminal:
        p.drawRoundedRect(QRectF(3, 4, 18, 16), 2.5, 2.5);
        polyline(p, {{7, 9}, {10.5, 12}, {7, 15}});
        polyline(p, {{12.5, 15.5}, {17, 15.5}});
        break;
    case Icon::QuickView:
        p.drawRoundedRect(QRectF(3, 4, 18, 16), 2.5, 2.5);
        polyline(p, {{11, 4}, {11, 20}});
        polyline(p, {{5.5, 9}, {8.5, 9}});
        polyline(p, {{5.5, 12}, {8.5, 12}});
        polyline(p, {{5.5, 15}, {8.5, 15}});
        p.drawEllipse(QPointF(16, 12), 2.6, 2.6);
        break;
    case Icon::Sync:
        polyline(p, {{4, 8}, {19, 8}});
        arrowHead(p, {19, 8}, {15, 4}, {15, 12});
        polyline(p, {{20, 16}, {5, 16}});
        arrowHead(p, {5, 16}, {9, 12}, {9, 20});
        break;
    case Icon::Zip:
        p.drawRoundedRect(QRectF(5, 3, 14, 18), 2, 2);
        for (double y = 3.5; y < 12; y += 3)
            polyline(p, {{12, y}, {12, y + 1.4}});
        p.drawRoundedRect(QRectF(9.5, 12.5, 5, 5), 1.2, 1.2);
        break;
    case Icon::Server:
        p.drawRoundedRect(QRectF(3.5, 3.5, 17, 7), 2, 2);
        p.drawRoundedRect(QRectF(3.5, 13.5, 17, 7), 2, 2);
        p.setBrush(solid);
        p.drawEllipse(QPointF(7.5, 7), 0.8, 0.8);
        p.drawEllipse(QPointF(7.5, 17), 0.8, 0.8);
        break;
    case Icon::Transfers:
        polyline(p, {{8, 19}, {8, 5}});
        arrowHead(p, {8, 5}, {4, 9}, {12, 9});
        polyline(p, {{16, 5}, {16, 19}});
        arrowHead(p, {16, 19}, {12, 15}, {20, 15});
        break;
    case Icon::Commands:
        polyline(p, {{13.5, 2.5}, {5.5, 13}, {11.5, 13}, {10.5, 21.5}, {18.5, 10.5}, {12.5, 10.5}, {13.5, 2.5}});
        break;
    case Icon::Settings: {
        p.drawEllipse(QPointF(12, 12), 3.2, 3.2);
        p.drawEllipse(QPointF(12, 12), 7, 7);
        for (int i = 0; i < 8; ++i) {
            const double a = i * M_PI / 4;
            polyline(p, {{12 + 7 * std::cos(a), 12 + 7 * std::sin(a)}, {12 + 10 * std::cos(a), 12 + 10 * std::sin(a)}});
        }
        break;
    }
    case Icon::Duplicates:
        p.drawRoundedRect(QRectF(3, 3, 11, 11), 2, 2);
        p.drawRoundedRect(QRectF(10, 10, 11, 11), 2, 2);
        polyline(p, {{12.5, 15.5}, {18.5, 15.5}});
        polyline(p, {{12.5, 18}, {18.5, 18}});
        break;
    case Icon::EmptyFolder: {
        QPen dashed = pen;
        dashed.setStyle(Qt::DashLine);
        p.setPen(dashed);
        folderShape(p, 3, 4, 18, 15);
        break;
    }
    case Icon::Filter:
        polyline(p, {{3, 5}, {21, 5}, {14, 13}, {14, 20}, {10, 18}, {10, 13}, {3, 5}});
        break;
    case Icon::Keyboard:
        p.drawRoundedRect(QRectF(2.5, 6, 19, 12), 2, 2);
        for (double x = 6; x <= 18; x += 3)
            polyline(p, {{x, 10}, {x + 0.1, 10}});
        polyline(p, {{7, 14.5}, {17, 14.5}});
        break;
    case Icon::Toolbar:
        p.drawRoundedRect(QRectF(2.5, 7, 19, 10), 2, 2);
        for (double x = 7; x <= 17; x += 5)
            p.drawEllipse(QPointF(x, 12), 1.5, 1.5);
        break;
    case Icon::Help:
        p.drawEllipse(QPointF(12, 12), 9, 9);
        {
            QPainterPath q;
            q.moveTo(9.2, 9.6);
            q.cubicTo(9.5, 6.2, 14.8, 6.2, 14.8, 9.6);
            q.cubicTo(14.8, 11.6, 12, 11.8, 12, 14);
            p.drawPath(q);
        }
        p.setBrush(solid);
        p.drawEllipse(QPointF(12, 17), 0.7, 0.7);
        break;
    case Icon::Update:
        polyline(p, {{12, 4}, {12, 15}});
        arrowHead(p, {12, 15}, {7, 10}, {17, 10});
        polyline(p, {{4, 18}, {4, 20}, {20, 20}, {20, 18}});
        break;
    case Icon::Exit:
        polyline(p, {{10, 4}, {4, 4}, {4, 20}, {10, 20}});
        polyline(p, {{9, 12}, {20, 12}});
        arrowHead(p, {20, 12}, {15.5, 7.5}, {15.5, 16.5});
        break;
    case Icon::Tabs:
        p.drawRoundedRect(QRectF(3, 8, 18, 12), 2, 2);
        polyline(p, {{3, 8}, {3, 5}, {10, 5}, {12, 8}});
        break;
    case Icon::Compare:
        p.drawRoundedRect(QRectF(2.5, 4.5, 8, 15), 1.8, 1.8);
        p.drawRoundedRect(QRectF(13.5, 4.5, 8, 15), 1.8, 1.8);
        polyline(p, {{5, 9}, {8, 9}});
        polyline(p, {{16, 9}, {19, 9}});
        polyline(p, {{5, 13}, {8, 13}});
        polyline(p, {{16, 13}, {19, 13}});
        break;
    case Icon::Folder:
        folderShape(p, 3, 4, 18, 15);
        break;
    case Icon::Network:
        p.drawEllipse(QPointF(12, 12), 9, 9);
        polyline(p, {{3, 12}, {21, 12}});
        {
            QPainterPath meridian;
            meridian.moveTo(12, 3);
            meridian.cubicTo(6.5, 8, 6.5, 16, 12, 21);
            meridian.cubicTo(17.5, 16, 17.5, 8, 12, 3);
            p.drawPath(meridian);
        }
        break;
    case Icon::None:
        break;
    }
}

} // namespace

QIcon makeIcon(Icon icon, const QColor& color) {
    QIcon result;
    if (icon == Icon::None)
        return result;
    for (const int size : {16, 20, 24, 32, 48, 64}) {
        QPixmap pixmap(size, size);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.scale(size / 24.0, size / 24.0);
        draw(painter, icon, color);
        painter.end();
        result.addPixmap(pixmap);
    }
    return result;
}

} // namespace rc::ui

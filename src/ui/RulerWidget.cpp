// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "RulerWidget.hpp"
#include "Viewport2D.hpp"
#include "core/AppSettings.hpp"
#include <QPainter>
#include <QMouseEvent>
#include <QContextMenuEvent>
#include <QMenu>
#include <QFont>
#include <QFontMetrics>
#include <QInputDialog>
#include <cmath>
#include <algorithm>

namespace degmill::ui {

RulerWidget::RulerWidget(Qt::Orientation orientation, QWidget* parent)
    : QWidget(parent), m_orientation(orientation) {
    setMouseTracking(true);
    if (m_orientation == Qt::Horizontal) {
        setFixedHeight(24);
    } else {
        setFixedWidth(24);
    }
}

void RulerWidget::setViewTransform(double zoomScale, double panOffset, double originWorldCoord) {
    m_zoomScale = zoomScale;
    m_panOffset = panOffset;
    m_originWorldCoord = originWorldCoord;
    update();
}

void RulerWidget::setCursorWorldCoord(double coord) {
    m_cursorWorldCoord = coord;
    update();
}

void RulerWidget::setGuidelines(const std::vector<double>& guidelines) {
    m_guidelines = guidelines;
    if (m_guidelinesLocked.size() != m_guidelines.size()) {
        m_guidelinesLocked.resize(m_guidelines.size(), false);
    }
    update();
}

void RulerWidget::setGuidelines(const std::vector<double>& guidelines, const std::vector<bool>& locked) {
    m_guidelines = guidelines;
    m_guidelinesLocked = locked;
    if (m_guidelinesLocked.size() != m_guidelines.size()) {
        m_guidelinesLocked.resize(m_guidelines.size(), false);
    }
    update();
}

void RulerWidget::setTheme(bool isLight) {
    if (m_isLight != isLight) {
        m_isLight = isLight;
        update();
    }
}

void RulerWidget::setDisplayUnit(core::Unit unit, int decimals) {
    m_displayUnit = unit;
    m_decimals = std::clamp(decimals, 2, 4);
    update();
}

double RulerWidget::screenToWorld(double screenPos) const {
    if (m_orientation == Qt::Horizontal) {
        return (screenPos - m_panOffset) / m_zoomScale;
    } else {
        return (m_panOffset - screenPos) / m_zoomScale;
    }
}

double RulerWidget::worldToScreen(double worldPos) const {
    if (m_orientation == Qt::Horizontal) {
        return m_panOffset + (worldPos * m_zoomScale);
    } else {
        return m_panOffset - (worldPos * m_zoomScale);
    }
}

void RulerWidget::paintEvent(QPaintEvent* /*event*/) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, false);

    // Background
    painter.fillRect(rect(), m_isLight ? QColor(0xEE, 0xEE, 0xEE) : QColor(36, 36, 36));

    // Outer border separator
    painter.setPen(m_isLight ? QColor(0xCB, 0xD5, 0xE1) : QColor(60, 60, 60));
    if (m_orientation == Qt::Horizontal) {
        painter.drawLine(0, height() - 1, width(), height() - 1);
    } else {
        painter.drawLine(width() - 1, 0, width() - 1, height());
    }

    const bool isInches = (m_displayUnit == core::Unit::Inches);
    const double unitScaleToMm = isInches ? core::AppSettings::kMmPerInch : 1.0;

    // Determine tick intervals in display units (mm or in)
    double majorInterval = 10.0;
    double mediumInterval = 5.0;
    double minorInterval = 1.0;

    if (isInches) {
        const double pixelsPerInch = m_zoomScale * core::AppSettings::kMmPerInch;
        if (pixelsPerInch > 120.0) {
            majorInterval = 0.25; mediumInterval = 0.125; minorInterval = 0.05;
        } else if (pixelsPerInch > 55.0) {
            majorInterval = 0.5;  mediumInterval = 0.25;  minorInterval = 0.05;
        } else if (pixelsPerInch > 25.0) {
            majorInterval = 1.0;  mediumInterval = 0.5;   minorInterval = 0.1;
        } else if (pixelsPerInch > 10.0) {
            majorInterval = 2.0;  mediumInterval = 1.0;   minorInterval = 0.25;
        } else if (pixelsPerInch > 4.0) {
            majorInterval = 5.0;  mediumInterval = 2.5;   minorInterval = 0.5;
        } else if (pixelsPerInch > 1.5) {
            majorInterval = 10.0; mediumInterval = 5.0;   minorInterval = 1.0;
        } else {
            majorInterval = 20.0; mediumInterval = 10.0;  minorInterval = 2.0;
        }
    } else {
        const double pixelsPerMm = m_zoomScale;
        if (pixelsPerMm > 15.0) {
            majorInterval = 5.0;   mediumInterval = 1.0;   minorInterval = 0.5;
        } else if (pixelsPerMm > 6.0) {
            majorInterval = 10.0;  mediumInterval = 5.0;   minorInterval = 1.0;
        } else if (pixelsPerMm > 2.0) {
            majorInterval = 20.0;  mediumInterval = 10.0;  minorInterval = 2.0;
        } else if (pixelsPerMm > 0.8) {
            majorInterval = 50.0;  mediumInterval = 25.0;  minorInterval = 5.0;
        } else if (pixelsPerMm > 0.2) {
            majorInterval = 100.0; mediumInterval = 50.0;  minorInterval = 10.0;
        } else {
            majorInterval = 500.0; mediumInterval = 250.0; minorInterval = 50.0;
        }
    }

    const double screenLength = (m_orientation == Qt::Horizontal) ? width() : height();
    const double worldMinMm = (m_orientation == Qt::Horizontal) ? screenToWorld(0.0) : screenToWorld(screenLength);
    const double worldMaxMm = (m_orientation == Qt::Horizontal) ? screenToWorld(screenLength) : screenToWorld(0.0);
    const double unitMin = worldMinMm / unitScaleToMm;
    const double unitMax = worldMaxMm / unitScaleToMm;

    const double startTick = std::floor(std::min(unitMin, unitMax) / minorInterval) * minorInterval;
    const double endTick = std::ceil(std::max(unitMin, unitMax) / minorInterval) * minorInterval;

    QFont font("Monospace", 7);
    painter.setFont(font);
    QFontMetrics fm(font);

    auto formatTickLabel = [isInches](double val) -> QString {
        if (std::abs(val) < 1e-6) val = 0.0;
        if (!isInches) {
            return QString::number(std::round(val));
        }
        return QString::number(val, 'g', 4);
    };

    // Draw ticks
    for (double u = startTick; u <= endTick + minorInterval * 0.25; u += minorInterval) {
        const double screenPos = worldToScreen(u * unitScaleToMm);
        if (screenPos < 0.0 || screenPos > screenLength) continue;

        // Check if major, medium or minor
        const double eps = minorInterval * 0.01;
        const bool isMajor = std::abs(std::remainder(u, majorInterval)) < eps;
        const bool isMedium = !isMajor && std::abs(std::remainder(u, mediumInterval)) < eps;

        int tickLen = 3;
        if (isMajor) tickLen = (m_orientation == Qt::Horizontal) ? 10 : 9;
        else if (isMedium) tickLen = 6;

        if (m_isLight) {
            painter.setPen(isMajor ? QColor(0x18, 0x18, 0x1B) : QColor(0x94, 0xA3, 0xB8));
        } else {
            painter.setPen(isMajor ? QColor(180, 180, 180) : QColor(90, 90, 90));
        }

        const QColor labelColor = m_isLight ? QColor(0x18, 0x18, 0x1B) : QColor(200, 200, 200);

        if (m_orientation == Qt::Horizontal) {
            painter.drawLine(QPointF(screenPos, height() - tickLen), QPointF(screenPos, height() - 1));
            if (isMajor) {
                const QString label = formatTickLabel(u);
                painter.setPen(labelColor);
                painter.drawText(QPointF(screenPos + 2.0, 10.0), label);
            }
        } else {
            painter.drawLine(QPointF(width() - tickLen, screenPos), QPointF(width() - 1, screenPos));
            if (isMajor) {
                const QString label = formatTickLabel(u);
                painter.setPen(labelColor);
                painter.save();
                painter.translate(10.0, screenPos - 2.0);
                painter.rotate(-90.0);
                painter.drawText(0, 0, label);
                painter.restore();
            }
        }
    }

    // Draw guidelines markers on ruler (matching guideline color #8A8A8A)
    for (size_t i = 0; i < m_guidelines.size(); ++i) {
        const double g = m_guidelines[i];
        const double sPos = worldToScreen(g);
        if (sPos >= 0.0 && sPos <= screenLength) {
            const bool isLocked = (i < m_guidelinesLocked.size()) && m_guidelinesLocked[i];
            const QColor markColor = isLocked ? QColor(0x71, 0x71, 0x7a) : QColor(0x8a, 0x8a, 0x8a);
            painter.setPen(markColor);
            painter.setBrush(markColor);
            if (m_orientation == Qt::Horizontal) {
                QPolygonF tri;
                tri << QPointF(sPos - 3, height() - 7) << QPointF(sPos + 3, height() - 7) << QPointF(sPos, height() - 1);
                painter.drawPolygon(tri);
                if (isLocked) {
                    painter.setPen(QColor(0x18, 0x18, 0x1b));
                    painter.drawPoint(QPointF(sPos, height() - 4));
                }
            } else {
                QPolygonF tri;
                tri << QPointF(width() - 7, sPos - 3) << QPointF(width() - 7, sPos + 3) << QPointF(width() - 1, sPos);
                painter.drawPolygon(tri);
                if (isLocked) {
                    painter.setPen(QColor(0x18, 0x18, 0x1b));
                    painter.drawPoint(QPointF(width() - 4, sPos));
                }
            }
        }
    }

    // Draw active cursor hairline tracking marker
    const double cursorScreenPos = worldToScreen(m_cursorWorldCoord);
    if (cursorScreenPos >= 0.0 && cursorScreenPos <= screenLength) {
        painter.setPen(QPen(QColor(255, 60, 60), 1.5));
        if (m_orientation == Qt::Horizontal) {
            painter.drawLine(QPointF(cursorScreenPos, 0), QPointF(cursorScreenPos, height()));
        } else {
            painter.drawLine(QPointF(0, cursorScreenPos), QPointF(width(), cursorScreenPos));
        }
    }
}

void RulerWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        m_isDraggingGuide = true;
        emit guidelineDragStarted(m_orientation);
    }
}

void RulerWidget::mouseMoveEvent(QMouseEvent* event) {
    const double pos = (m_orientation == Qt::Horizontal) ? event->position().x() : event->position().y();
    m_cursorWorldCoord = screenToWorld(pos);
    if (m_isDraggingGuide) {
        emit guidelineDragMoved(event->position(), m_orientation);
    }
    update();
}

void RulerWidget::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && m_isDraggingGuide) {
        m_isDraggingGuide = false;
        emit guidelineDragReleased(event->position(), m_orientation);
        update();
    }
}

void RulerWidget::mouseDoubleClickEvent(QMouseEvent* event) {
    if (event->button() != Qt::LeftButton) return;
    const double pos = (m_orientation == Qt::Horizontal) ? event->position().x() : event->position().y();
    for (size_t i = 0; i < m_guidelines.size(); ++i) {
        const double sPos = worldToScreen(m_guidelines[i]);
        if (std::abs(pos - sPos) <= 6.0) {
            const bool isLocked = (i < m_guidelinesLocked.size()) && m_guidelinesLocked[i];
            if (isLocked) return; // Locked guideline cannot be moved via double-click!
            bool ok = false;
            const QString uTag = (m_displayUnit == core::Unit::Inches) ? QStringLiteral("in") : QStringLiteral("mm");
            const QString label = (m_orientation == Qt::Horizontal)
                ? tr("Vertical Guideline X (%1):").arg(uTag)
                : tr("Horizontal Guideline Y (%1):").arg(uTag);
            const double curDisp = core::AppSettings::mmToUnit(m_guidelines[i], m_displayUnit);
            const double newDisp = QInputDialog::getDouble(
                this, tr("Guideline Position"),
                label,
                curDisp, -100000.0, 100000.0, m_decimals, &ok
            );
            if (ok) {
                const double newCoord = core::AppSettings::unitToMm(newDisp, m_displayUnit);
                m_guidelines[i] = newCoord;
                update();
                emit guidelineModified(i, newCoord, m_orientation);
            }
            return;
        }
    }
}

void RulerWidget::contextMenuEvent(QContextMenuEvent* event) {
    const double pos = (m_orientation == Qt::Horizontal) ? event->pos().x() : event->pos().y();
    for (size_t i = 0; i < m_guidelines.size(); ++i) {
        const double sPos = worldToScreen(m_guidelines[i]);
        if (std::abs(pos - sPos) <= 6.0) {
            const bool isLocked = (i < m_guidelinesLocked.size()) && m_guidelinesLocked[i];
            const double curCoord = m_guidelines[i];

            QMenu menu(this);
            menu.setStyleSheet(Viewport2D::contextMenuStyleSheet(m_isLight));

            auto* actLock = menu.addAction(isLocked ? tr("Unlock Guideline") : tr("Lock Guideline"));
            auto* actPos = menu.addAction(tr("Set Position..."));
            menu.addSeparator();
            auto* actDel = menu.addAction(tr("Delete Guideline"));
            actDel->setEnabled(!isLocked);

            connect(actLock, &QAction::triggered, this, [this, i, isLocked] {
                emit guidelineLockToggled(i, m_orientation, !isLocked);
            });
            connect(actPos, &QAction::triggered, this, [this, i, curCoord] {
                bool ok = false;
                const QString uTag = (m_displayUnit == core::Unit::Inches) ? QStringLiteral("in") : QStringLiteral("mm");
                const QString label = (m_orientation == Qt::Horizontal)
                    ? tr("Vertical Guideline X (%1):").arg(uTag)
                    : tr("Horizontal Guideline Y (%1):").arg(uTag);
                const double curDisp = core::AppSettings::mmToUnit(curCoord, m_displayUnit);
                const double newDisp = QInputDialog::getDouble(
                    this, tr("Guideline Position"), label, curDisp, -100000.0, 100000.0, m_decimals, &ok
                );
                if (ok) {
                    emit guidelineModified(i, core::AppSettings::unitToMm(newDisp, m_displayUnit), m_orientation);
                }
            });
            connect(actDel, &QAction::triggered, this, [this, i] {
                emit guidelineDeleted(i, m_orientation);
            });

            menu.exec(event->globalPos());
            event->accept();
            return;
        }
    }
}

} // namespace degmill::ui

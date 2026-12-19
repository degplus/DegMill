// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#include "StartView.hpp"
#include "core/ProjectDocument.hpp"
#include <QFileInfo>
#include <QDateTime>
#include <QPixmap>
#include <QGraphicsDropShadowEffect>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QBrush>
#include <QIcon>
#include <QMouseEvent>
#include <QTimer>
#include <QCoreApplication>

namespace degmill::ui {

// =============================================================================
// ThemePillSwitch Implementation
// =============================================================================
ThemePillSwitch::ThemePillSwitch(QWidget* parent) : QWidget(parent) {
    setFixedSize(60, 28);
    setCursor(Qt::PointingHandCursor);
    setToolTip(tr("Toggle Dark / Light Theme"));
}

void ThemePillSwitch::setIsLight(bool light) {
    if (m_isLight != light) {
        m_isLight = light;
        update();
    }
}

void ThemePillSwitch::paintEvent(QPaintEvent* /*event*/) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    const QRectF trackRect(1.0, 1.0, width() - 2.0, height() - 2.0);
    const qreal radius = trackRect.height() / 2.0;

    // 1. Track Background
    if (m_isLight) {
        painter.setBrush(QColor(0xEE, 0xEE, 0xEE));
        painter.setPen(QPen(QColor(0xCB, 0xD5, 0xE1), 1.0));
    } else {
        painter.setBrush(QColor(0x21, 0x21, 0x24));
        painter.setPen(QPen(QColor(0x38, 0x38, 0x3C), 1.0));
    }
    painter.drawRoundedRect(trackRect, radius, radius);

    // 2. Animated Pill Slider Thumb (Drawn FIRST so icons pop on top)
    const qreal thumbDiam = height() - 6.0;
    const qreal thumbX = m_isLight ? (width() - thumbDiam - 3.0) : 3.0;
    const QRectF thumbRect(thumbX, 3.0, thumbDiam, thumbDiam);

    QLinearGradient thumbGrad(thumbRect.topLeft(), thumbRect.bottomRight());
    thumbGrad.setColorAt(0.0, QColor(0xFF, 0x8C, 0x00));
    thumbGrad.setColorAt(1.0, QColor(0xD9, 0x77, 0x24));

    painter.setBrush(thumbGrad);
    painter.setPen(QPen(QColor(0xB4, 0x53, 0x09), 0.8));
    painter.drawEllipse(thumbRect);

    // 3. Crisp Vector Icons: Moon on left, Sun on right
    const double moonCx = 14.0;
    const double moonCy = height() / 2.0;
    const double sunCx = width() - 14.0;
    const double sunCy = height() / 2.0;

    // Draw Crescent Moon
    {
        painter.save();
        painter.setPen(Qt::NoPen);
        const QColor moonColor = (!m_isLight) ? QColor(0xFF, 0xFF, 0xFF) : QColor(0x94, 0xA3, 0xB8);
        painter.setBrush(moonColor);

        QPainterPath moonPath;
        moonPath.addEllipse(QPointF(moonCx, moonCy), 5.5, 5.5);
        QPainterPath clipCircle;
        clipCircle.addEllipse(QPointF(moonCx + 3.2, moonCy - 2.2), 5.0, 5.0);
        painter.drawPath(moonPath.subtracted(clipCircle));

        // Subtle decorative star
        painter.drawEllipse(QPointF(moonCx + 3.2, moonCy + 2.5), 0.9, 0.9);
        painter.restore();
    }

    // Draw Sun with radiating rays
    {
        painter.save();
        const QColor sunColor = m_isLight ? QColor(0xFF, 0xFF, 0xFF) : QColor(0x71, 0x71, 0x7A);
        painter.setPen(Qt::NoPen);
        painter.setBrush(sunColor);
        painter.drawEllipse(QPointF(sunCx, sunCy), 3.2, 3.2);

        // 8 crisp rays
        painter.setPen(QPen(sunColor, 1.2, Qt::SolidLine, Qt::RoundCap));
        const double r1 = 4.8;
        const double r2 = 6.8;
        for (int i = 0; i < 8; ++i) {
            const double angle = i * (3.14159265358979323846 / 4.0);
            painter.drawLine(QPointF(sunCx + r1 * std::cos(angle), sunCy + r1 * std::sin(angle)),
                             QPointF(sunCx + r2 * std::cos(angle), sunCy + r2 * std::sin(angle)));
        }
        painter.restore();
    }
}

void ThemePillSwitch::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        m_isLight = !m_isLight;
        repaint();
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        // Small 35ms delay to guarantee the OS window manager and compositor
        // commit and present the flipped knob frame to the display buffer
        // before the heavy synchronous stylesheet recalculation begins
        QTimer::singleShot(35, this, [this] {
            emit toggled(m_isLight);
        });
    }
}

// =============================================================================
// StartView Implementation
// =============================================================================
StartView::StartView(QWidget* parent) : QWidget(parent) {
    setupUi();
    updateTheme(false);
    refreshRecentProjects();
}

void StartView::setupUi() {
    // Root container styling
    setStyleSheet(QStringLiteral(
        "QWidget { background-color: #141416; font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif; }"
    ));

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // 1. Top Header Bar (Branding, Logo & Quick Links)
    rootLayout->addWidget(createHeaderBar(), 0);

    // 2. Central Content Dashboard Area
    m_contentArea = new QWidget(this);
    m_contentArea->setStyleSheet(QStringLiteral("background-color: #141416;"));
    auto* contentLayout = new QHBoxLayout(m_contentArea);
    contentLayout->setContentsMargins(48, 36, 48, 36);
    contentLayout->setSpacing(40);

    // Left Column: Quick Actions Cards (Fixed width)
    contentLayout->addWidget(createQuickActionsPanel(), 0);

    // Right Column: Recent Models List (Expands)
    contentLayout->addWidget(createRecentModelsPanel(), 1);

    rootLayout->addWidget(m_contentArea, 1);
}

QWidget* StartView::createHeaderBar() {
    m_headerWidget = new QWidget(this);
    m_headerWidget->setFixedHeight(72);
    m_headerWidget->setStyleSheet(QStringLiteral(
        "background-color: #18181B; border-bottom: 1px solid #2B2B30;"
    ));

    auto* layout = new QHBoxLayout(m_headerWidget);
    layout->setContentsMargins(40, 0, 40, 0);
    layout->setSpacing(20);

    // Official Logo (Transparent Background)
    m_logoLabel = new QLabel(m_headerWidget);
    QPixmap logoPix(QStringLiteral(":/branding/degmill_logo_dark_transp.png"));
    if (!logoPix.isNull()) {
        m_logoLabel->setPixmap(logoPix.scaledToHeight(48, Qt::SmoothTransformation));
    } else {
        m_logoLabel->setText(QStringLiteral(
            "<span style='color: #FF8C00; font-size: 24px; font-weight: 900; letter-spacing: 1px;'>DEG</span>"
            "<span style='color: #FFFFFF; font-size: 20px; font-weight: 700; letter-spacing: 1px;'>MILL</span>"
        ));
    }
    layout->addWidget(m_logoLabel);

    // Subtitle / Tagline
    m_taglineLabel = new QLabel(tr(
        "<span style='color: #71717A; font-size: 12px; font-weight: 500; margin-left: 8px;'>"
        "• Professional CAD/CAM System</span>"
    ), m_headerWidget);
    layout->addWidget(m_taglineLabel);

    layout->addStretch();

    return m_headerWidget;
}

void StartView::updateTheme(bool isLight) {
    if (m_logoLabel) {
        const QString logoRes = isLight
            ? QStringLiteral(":/branding/degmill_logo_light_transp.png")
            : QStringLiteral(":/branding/degmill_logo_dark_transp.png");
        QPixmap logoPix(logoRes);
        if (!logoPix.isNull()) {
            m_logoLabel->setPixmap(logoPix.scaledToHeight(48, Qt::SmoothTransformation));
        }
    }
    if (m_headerWidget) {
        m_headerWidget->setStyleSheet(isLight
            ? QStringLiteral("background-color: #FFFFFF; border-bottom: 1px solid #E2E8F0;")
            : QStringLiteral("background-color: #18181B; border-bottom: 1px solid #2B2B30;"));
    }
    if (m_taglineLabel) {
        m_taglineLabel->setStyleSheet(isLight
            ? QStringLiteral("color: #64748B; font-size: 12px; font-weight: 500; margin-left: 8px;")
            : QStringLiteral("color: #71717A; font-size: 12px; font-weight: 500; margin-left: 8px;"));
    }
    if (m_contentArea) {
        m_contentArea->setStyleSheet(isLight
            ? QStringLiteral("background-color: #F4F4F6;")
            : QStringLiteral("background-color: #141416;"));
    }
    setStyleSheet(isLight
        ? QStringLiteral("QWidget { background-color: #F4F4F6; font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif; }")
        : QStringLiteral("QWidget { background-color: #141416; font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif; }"));

    if (m_quickActionsTitle) {
        m_quickActionsTitle->setStyleSheet(isLight
            ? QStringLiteral("color: #71717A; font-size: 11px; font-weight: 700; letter-spacing: 1.2px; text-transform: uppercase;")
            : QStringLiteral("color: #A1A1AA; font-size: 11px; font-weight: 700; letter-spacing: 1.2px; text-transform: uppercase;"));
    }
    if (m_resourcesTitle) {
        m_resourcesTitle->setStyleSheet(isLight
            ? QStringLiteral("color: #71717A; font-size: 11px; font-weight: 700; letter-spacing: 1.2px; background: transparent;")
            : QStringLiteral("color: #A1A1AA; font-size: 11px; font-weight: 700; letter-spacing: 1.2px; background: transparent;"));
    }
    const QString resourceBtnStyle = isLight
        ? QStringLiteral(
            "QPushButton {"
            "  background-color: #FFFFFF;"
            "  color: #334155;"
            "  border: 1px solid #E2E8F0;"
            "  border-radius: 6px;"
            "  padding: 7px 12px;"
            "  font-size: 12px;"
            "  font-weight: 600;"
            "  text-align: left;"
            "}"
            "QPushButton:hover {"
            "  background-color: #F1F5F9;"
            "  color: #18181B;"
            "  border-color: #D97724;"
            "}"
            "QPushButton:pressed {"
            "  background-color: #E2E8F0;"
            "}"
            "QPushButton:disabled {"
            "  background-color: #F1F5F9;"
            "  color: #94A3B8;"
            "  border-color: #E2E8F0;"
            "}")
        : QStringLiteral(
            "QPushButton {"
            "  background-color: #18181B;"
            "  color: #D4D4D8;"
            "  border: 1px solid #2E2E36;"
            "  border-radius: 6px;"
            "  padding: 7px 12px;"
            "  font-size: 12px;"
            "  font-weight: 600;"
            "  text-align: left;"
            "}"
            "QPushButton:hover {"
            "  background-color: #232329;"
            "  color: #FFFFFF;"
            "  border-color: #D97724;"
            "}"
            "QPushButton:pressed {"
            "  background-color: #2A2A32;"
            "}"
            "QPushButton:disabled {"
            "  background-color: #141416;"
            "  color: #52525B;"
            "  border-color: #27272A;"
            "}");
    for (QPushButton* resBtn : {m_btnUserManual, m_btnReportBug, m_btnSupportDonate}) {
        if (resBtn) {
            resBtn->setStyleSheet(resourceBtnStyle);
        }
    }
    if (m_recentModelsTitle) {
        m_recentModelsTitle->setStyleSheet(isLight
            ? QStringLiteral("color: #71717A; font-size: 11px; font-weight: 700; letter-spacing: 1.2px; text-transform: uppercase;")
            : QStringLiteral("color: #A1A1AA; font-size: 11px; font-weight: 700; letter-spacing: 1.2px; text-transform: uppercase;"));
    }
    if (m_recentSubHint) {
        m_recentSubHint->setStyleSheet(isLight
            ? QStringLiteral("color: #94A3B8; font-size: 11px; font-style: italic;")
            : QStringLiteral("color: #71717A; font-size: 11px; font-style: italic;"));
    }

    if (m_cardNewModel) {
        m_cardNewModel->setStyleSheet(isLight
            ? QStringLiteral(
                "QPushButton {"
                "  background-color: #FFFFFF;"
                "  border: 1px solid #E2E8F0;"
                "  border-radius: 8px;"
                "  padding: 16px;"
                "  text-align: left;"
                "}"
                "QPushButton:hover {"
                "  background-color: #EEEEEE;"
                "  border: 1px solid #D97724;"
                "}")
            : QStringLiteral(
                "QPushButton {"
                "  background-color: #1F1F24;"
                "  border: 1px solid #33333A;"
                "  border-radius: 8px;"
                "  padding: 16px;"
                "  text-align: left;"
                "}"
                "QPushButton:hover {"
                "  background-color: #26262D;"
                "  border: 1px solid #FF8C00;"
                "}"));
    }
    if (m_lblNewHeader) {
        m_lblNewHeader->setText(isLight
            ? tr(
                "<div style='font-size: 15px; font-weight: 700; color: #18181B;'>"
                "<span style='color: #D97724; font-size: 17px; margin-right: 8px;'>+</span> New Model"
                "</div>")
            : tr(
                "<div style='font-size: 15px; font-weight: 700; color: #FFFFFF;'>"
                "<span style='color: #FF8C00; font-size: 17px; margin-right: 8px;'>+</span> New Model"
                "</div>"));
    }
    if (m_lblNewDesc) {
        m_lblNewDesc->setText(isLight
            ? tr(
                "<div style='font-size: 12px; color: #64748B; line-height: 1.4;'>"
                "Create a new planar CAD/CAM model with custom dimensions, resolution and origin."
                "</div>")
            : tr(
                "<div style='font-size: 12px; color: #9CA3AF; line-height: 1.4;'>"
                "Create a new planar CAD/CAM model with custom dimensions, resolution and origin."
                "</div>"));
    }

    if (m_cardOpenModel) {
        m_cardOpenModel->setStyleSheet(isLight
            ? QStringLiteral(
                "QPushButton {"
                "  background-color: #FFFFFF;"
                "  border: 1px solid #E2E8F0;"
                "  border-radius: 8px;"
                "  padding: 16px;"
                "  text-align: left;"
                "}"
                "QPushButton:hover {"
                "  background-color: #EEEEEE;"
                "  border: 1px solid #D97724;"
                "}")
            : QStringLiteral(
                "QPushButton {"
                "  background-color: #1F1F24;"
                "  border: 1px solid #33333A;"
                "  border-radius: 8px;"
                "  padding: 16px;"
                "  text-align: left;"
                "}"
                "QPushButton:hover {"
                "  background-color: #26262D;"
                "  border: 1px solid #FF8C00;"
                "}"));
    }
    if (m_lblOpenHeader) {
        m_lblOpenHeader->setText(isLight
            ? tr(
                "<div style='font-size: 15px; font-weight: 700; color: #18181B;'>"
                "<span style='color: #D97724; font-size: 15px; font-weight: 900; margin-right: 8px;'>[ ↗ ]</span> Open Existing Model"
                "</div>")
            : tr(
                "<div style='font-size: 15px; font-weight: 700; color: #FFFFFF;'>"
                "<span style='color: #FF8C00; font-size: 15px; font-weight: 900; margin-right: 8px;'>[ ↗ ]</span> Open Existing Model"
                "</div>"));
    }
    if (m_lblOpenDesc) {
        m_lblOpenDesc->setText(isLight
            ? tr(
                "<div style='font-size: 12px; color: #64748B; line-height: 1.4;'>"
                "Open an existing .deg project, legacy .art model, or vector drawings (DXF/SVG)."
                "</div>")
            : tr(
                "<div style='font-size: 12px; color: #9CA3AF; line-height: 1.4;'>"
                "Open an existing .deg project, legacy .art model, or vector drawings (DXF/SVG)."
                "</div>"));
    }

    if (m_recentContainer) {
        m_recentContainer->setStyleSheet(isLight
            ? QStringLiteral("background-color: #FFFFFF; border: 1px solid #E2E8F0; border-radius: 8px;")
            : QStringLiteral("background-color: #1B1B1F; border: 1px solid #2B2B32; border-radius: 8px;"));
    }
    if (m_recentListWidget) {
        m_recentListWidget->setStyleSheet(isLight
            ? QStringLiteral(
                "QListWidget {"
                "  background: transparent;"
                "  border: none;"
                "  padding: 8px;"
                "  outline: none;"
                "}"
                "QListWidget::item {"
                "  background-color: #F8FAFC;"
                "  border: 1px solid #E2E8F0;"
                "  border-radius: 6px;"
                "  margin-bottom: 8px;"
                "  padding: 12px 16px;"
                "  color: #18181B;"
                "}"
                "QListWidget::item:hover {"
                "  background-color: #EEEEEE;"
                "  border-left: 3px solid #D97724;"
                "}"
                "QListWidget::item:selected {"
                "  background-color: #EEEEEE;"
                "  border-left: 3px solid #D97724;"
                "  color: #18181B;"
                "}")
            : QStringLiteral(
                "QListWidget {"
                "  background: transparent;"
                "  border: none;"
                "  padding: 8px;"
                "  outline: none;"
                "}"
                "QListWidget::item {"
                "  background-color: #212126;"
                "  border: 1px solid #2E2E36;"
                "  border-radius: 6px;"
                "  margin-bottom: 8px;"
                "  padding: 12px 16px;"
                "  color: #E4E4E7;"
                "}"
                "QListWidget::item:hover {"
                "  background-color: #2A2A2E;"
                "  border-left: 3px solid #D97724;"
                "}"
                "QListWidget::item:selected {"
                "  background-color: #38383E;"
                "  border-left: 3px solid #D97724;"
                "  color: #FFFFFF;"
                "}"));
    }
}

QWidget* StartView::createQuickActionsPanel() {
    auto* panel = new QWidget(this);
    panel->setFixedWidth(330);
    panel->setStyleSheet(QStringLiteral("background: transparent;"));

    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(18);

    // Section Title
    m_quickActionsTitle = new QLabel(tr("QUICK ACTIONS"), panel);
    m_quickActionsTitle->setStyleSheet(QStringLiteral(
        "color: #A1A1AA; font-size: 11px; font-weight: 700; letter-spacing: 1.2px; text-transform: uppercase;"
    ));
    layout->addWidget(m_quickActionsTitle);

    // 1. Card: New Model
    m_cardNewModel = new QPushButton(panel);
    m_cardNewModel->setCursor(Qt::PointingHandCursor);
    m_cardNewModel->setFixedHeight(110);
    m_cardNewModel->setStyleSheet(QStringLiteral(
        "QPushButton {"
        "  background-color: #1F1F24;"
        "  border: 1px solid #33333A;"
        "  border-radius: 8px;"
        "  padding: 16px;"
        "  text-align: left;"
        "}"
        "QPushButton:hover {"
        "  background-color: #26262D;"
        "  border: 1px solid #FF8C00;"
        "}"
    ));

    auto* cardNewLayout = new QVBoxLayout(m_cardNewModel);
    cardNewLayout->setContentsMargins(16, 12, 16, 12);
    cardNewLayout->setSpacing(4);

    m_lblNewHeader = new QLabel(tr(
        "<div style='font-size: 15px; font-weight: 700; color: #FFFFFF;'>"
        "<span style='color: #FF8C00; font-size: 17px; margin-right: 8px;'>+</span> New Model"
        "</div>"
    ), m_cardNewModel);
    m_lblNewHeader->setAttribute(Qt::WA_TransparentForMouseEvents);

    m_lblNewDesc = new QLabel(tr(
        "<div style='font-size: 12px; color: #9CA3AF; line-height: 1.4;'>"
        "Create a new planar CAD/CAM model with custom dimensions, resolution and origin."
        "</div>"
    ), m_cardNewModel);
    m_lblNewDesc->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_lblNewDesc->setWordWrap(true);

    cardNewLayout->addWidget(m_lblNewHeader);
    cardNewLayout->addWidget(m_lblNewDesc);
    cardNewLayout->addStretch();

    connect(m_cardNewModel, &QPushButton::clicked, this, &StartView::newModelRequested);
    layout->addWidget(m_cardNewModel);

    // 2. Card: Open Model
    m_cardOpenModel = new QPushButton(panel);
    m_cardOpenModel->setCursor(Qt::PointingHandCursor);
    m_cardOpenModel->setFixedHeight(110);
    m_cardOpenModel->setStyleSheet(QStringLiteral(
        "QPushButton {"
        "  background-color: #1F1F24;"
        "  border: 1px solid #33333A;"
        "  border-radius: 8px;"
        "  padding: 16px;"
        "  text-align: left;"
        "}"
        "QPushButton:hover {"
        "  background-color: #26262D;"
        "  border: 1px solid #FF8C00;"
        "}"
    ));

    auto* cardOpenLayout = new QVBoxLayout(m_cardOpenModel);
    cardOpenLayout->setContentsMargins(16, 12, 16, 12);
    cardOpenLayout->setSpacing(4);

    m_lblOpenHeader = new QLabel(tr(
        "<div style='font-size: 15px; font-weight: 700; color: #FFFFFF;'>"
        "<span style='color: #FF8C00; font-size: 15px; font-weight: 900; margin-right: 8px;'>[ ↗ ]</span> Open Existing Model"
        "</div>"
    ), m_cardOpenModel);
    m_lblOpenHeader->setAttribute(Qt::WA_TransparentForMouseEvents);

    m_lblOpenDesc = new QLabel(tr(
        "<div style='font-size: 12px; color: #9CA3AF; line-height: 1.4;'>"
        "Open an existing .deg project, legacy .art model, or vector drawings (DXF/SVG)."
        "</div>"
    ), m_cardOpenModel);
    m_lblOpenDesc->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_lblOpenDesc->setWordWrap(true);

    cardOpenLayout->addWidget(m_lblOpenHeader);
    cardOpenLayout->addWidget(m_lblOpenDesc);
    cardOpenLayout->addStretch();

    connect(m_cardOpenModel, &QPushButton::clicked, this, &StartView::openModelRequested);
    layout->addWidget(m_cardOpenModel);

    layout->addStretch();

    // 3. Discrete Community & Resources shortcuts
    m_resourcesTitle = new QLabel(tr("RESOURCES & COMMUNITY"), panel);
    layout->addWidget(m_resourcesTitle);

    auto* resRow = new QVBoxLayout();
    resRow->setContentsMargins(0, 0, 0, 0);
    resRow->setSpacing(6);

    auto makeResourceBtn = [&](const QString& label, const QString& tip) -> QPushButton* {
        auto* btn = new QPushButton(label, panel);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setToolTip(tip);
        resRow->addWidget(btn);
        return btn;
    };

    m_btnUserManual = makeResourceBtn(
        tr("User Manual (F1)"),
        tr("Open the online DegMill user manual in your default browser"));
    m_btnReportBug = makeResourceBtn(
        tr("Report a Bug"),
        tr("Open a pre-filled bug report form on GitHub"));
    m_btnSupportDonate = makeResourceBtn(
        tr("Support / Donate"),
        tr("Support DegMill development with a voluntary contribution"));

    connect(m_btnUserManual, &QPushButton::clicked, this, &StartView::userManualRequested);
    connect(m_btnReportBug, &QPushButton::clicked, this, &StartView::reportBugRequested);
    connect(m_btnSupportDonate, &QPushButton::clicked, this, &StartView::supportDonateRequested);

    layout->addLayout(resRow);
    return panel;
}

QWidget* StartView::createRecentModelsPanel() {
    auto* panel = new QWidget(this);
    panel->setStyleSheet(QStringLiteral("background: transparent;"));

    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(18);

    // Section Title & Hint
    auto* headerRow = new QHBoxLayout();
    m_recentModelsTitle = new QLabel(tr("RECENT MODELS"), panel);
    m_recentModelsTitle->setStyleSheet(QStringLiteral(
        "color: #A1A1AA; font-size: 11px; font-weight: 700; letter-spacing: 1.2px; text-transform: uppercase;"
    ));
    headerRow->addWidget(m_recentModelsTitle);
    headerRow->addStretch();

    m_recentSubHint = new QLabel(tr("Double-click to open"), panel);
    m_recentSubHint->setStyleSheet(QStringLiteral("color: #71717A; font-size: 11px; font-style: italic;"));
    headerRow->addWidget(m_recentSubHint);
    layout->addLayout(headerRow);

    // List Container
    m_recentContainer = new QWidget(panel);
    m_recentContainer->setStyleSheet(QStringLiteral(
        "background-color: #1B1B1F; border: 1px solid #2B2B32; border-radius: 8px;"
    ));
    auto* containerLayout = new QVBoxLayout(m_recentContainer);
    containerLayout->setContentsMargins(1, 1, 1, 1);

    m_recentListWidget = new QListWidget(m_recentContainer);
    m_recentListWidget->setStyleSheet(QStringLiteral(
        "QListWidget {"
        "  background: transparent;"
        "  border: none;"
        "  padding: 8px;"
        "  outline: none;"
        "}"
        "QListWidget::item {"
        "  background-color: #212126;"
        "  border: 1px solid #2E2E36;"
        "  border-radius: 6px;"
        "  margin-bottom: 8px;"
        "  padding: 12px 16px;"
        "  color: #E4E4E7;"
        "}"
        "QListWidget::item:hover {"
        "  background-color: #2A2A2E;"
        "  border-left: 3px solid #D97724;"
        "}"
        "QListWidget::item:selected {"
        "  background-color: #38383E;"
        "  border-left: 3px solid #D97724;"
        "  color: #FFFFFF;"
        "}"
    ));

    m_recentListWidget->setIconSize(QSize(22, 22));

    connect(m_recentListWidget, &QListWidget::itemDoubleClicked,
            this, &StartView::onRecentItemDoubleClicked);

    containerLayout->addWidget(m_recentListWidget);
    layout->addWidget(m_recentContainer, 1);

    return panel;
}

void StartView::refreshRecentProjects() {
    m_recentListWidget->clear();
    const QStringList files = core::ProjectDocument::recentFiles();

    int validCount = 0;
    for (const QString& filePath : files) {
        if (filePath.isEmpty()) continue;
        QFileInfo fi(filePath);

        auto* item = new QListWidgetItem(m_recentListWidget);
        item->setIcon(QIcon(QStringLiteral(":/icons/icons/file/doc-open.svg")));
        const QString lastModified = fi.exists()
            ? fi.lastModified().toString(QStringLiteral("yyyy-MM-dd hh:mm"))
            : tr("File not found");

        item->setText(tr("%1\n%2  •  Modified: %3")
            .arg(fi.fileName(), fi.absolutePath(), lastModified));
        item->setData(Qt::UserRole, fi.absoluteFilePath());
        validCount++;
    }

    if (validCount == 0) {
        auto* emptyItem = new QListWidgetItem(m_recentListWidget);
        emptyItem->setText(tr(
            "No recent models found.\n"
            "Click 'New Model' or 'Open Existing Model' on the left to begin designing."
        ));
        emptyItem->setFlags(Qt::NoItemFlags);
        emptyItem->setTextAlignment(Qt::AlignCenter);
        emptyItem->setForeground(QBrush(QColor(113, 113, 122)));
    }
}

void StartView::onRecentItemDoubleClicked(QListWidgetItem* item) {
    if (!item) return;
    const QString path = item->data(Qt::UserRole).toString();
    if (!path.isEmpty()) {
        emit openRecentProjectRequested(path);
    }
}

} // namespace degmill::ui

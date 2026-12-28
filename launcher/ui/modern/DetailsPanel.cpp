// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 */
#include "DetailsPanel.h"

#include <QLabel>
#include <QPainter>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>
#include <QVBoxLayout>

#include "Application.h"
#include "ModernStyle.h"
#include "VersionBadge.h"
#include "settings/SettingsObject.h"
#include "ui/widgets/InfoFrame.h"

namespace {
constexpr int s_iconSize = 64;
constexpr const char* s_widthSetting = "DetailsPanelWidth";
// the rest is told by the title
constexpr int s_maximumItems = 6;

QLabel* wrappedLabel(QWidget* parent)
{
    auto* label = new QLabel(parent);
    label->setWordWrap(true);
    label->setMinimumWidth(1);
    label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Minimum);
    label->setOpenExternalLinks(true);
    return label;
}

QFrame* separator(QWidget* parent)
{
    auto* line = new QFrame(parent);
    line->setObjectName(QStringLiteral("detailsLine"));
    line->setFrameShape(QFrame::HLine);
    return line;
}

QString cssColor(QColor color, qreal alpha)
{
    return QStringLiteral("rgba(%1, %2, %3, %4)").arg(color.red()).arg(color.green()).arg(color.blue()).arg(alpha);
}

class GripHandle : public QSplitterHandle {
   public:
    explicit GripHandle(QSplitter* parent) : QSplitterHandle(Qt::Horizontal, parent)
    {
        setAttribute(Qt::WA_Hover);
        setToolTip(DetailsPanel::tr("Drag to resize"));
    }

   protected:
    void paintEvent([[maybe_unused]] QPaintEvent* event) override
    {
        if (!underMouse()) {
            return;
        }
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        QColor color = palette().color(QPalette::Text);
        color.setAlphaF(0.4F);
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawRoundedRect(QRectF((width() - 3) / 2.0, (height() - 36) / 2.0, 3, 36), 1.5, 1.5);
    }
};
}  // namespace

DetailsPanel::DetailsPanel(QWidget* parent) : QFrame(parent)
{
    setObjectName(QStringLiteral("detailsPanel"));
    setMinimumWidth(250);

    m_message = wrappedLabel(this);
    m_message->setAlignment(Qt::AlignCenter);

    m_content = new QWidget(this);
    m_icon = new QLabel(m_content);
    m_icon->setFixedSize(s_iconSize, s_iconSize);
    m_title = wrappedLabel(m_content);
    m_title->setTextFormat(Qt::RichText);
    m_title->setObjectName(QStringLiteral("detailsTitle"));
    m_badge = new QLabel(m_content);
    m_subtitle = wrappedLabel(m_content);
    m_notice = wrappedLabel(m_content);
    m_scroll = new QScrollArea(m_content);
    m_scroll->setWidgetResizable(true);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto* subtitleLayout = new QHBoxLayout();
    subtitleLayout->setSpacing(7);
    subtitleLayout->addWidget(m_badge);
    subtitleLayout->addWidget(m_subtitle, 1);
    auto* namesBox = new QWidget(m_content);
    namesBox->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto* names = new QVBoxLayout(namesBox);
    names->setContentsMargins(0, 0, 0, 0);
    names->setSpacing(4);
    names->addStretch();
    names->addWidget(m_title);
    names->addLayout(subtitleLayout);
    names->addStretch();
    auto* header = new QHBoxLayout();
    header->setSpacing(14);
    header->addWidget(m_icon, 0, Qt::AlignTop);
    header->addWidget(namesBox, 1);

    m_layout = new QVBoxLayout(m_content);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(12);
    m_layout->addLayout(header);
    m_layout->addWidget(m_notice);
    m_line = separator(m_content);
    m_layout->addWidget(m_line);
    m_layout->addWidget(m_scroll, 1);

    auto* scrolled = new QWidget();
    m_actionsLine = separator(scrolled);
    m_scrollLayout = new QVBoxLayout(scrolled);
    m_scrollLayout->setContentsMargins(0, 0, 8, 0);
    m_scrollLayout->setSpacing(12);
    m_scrollLayout->addWidget(m_actionsLine);
    m_scrollLayout->addStretch();
    m_scroll->setWidget(scrolled);
    m_scroll->viewport()->setAutoFillBackground(false);
    scrolled->setAutoFillBackground(false);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 16, 10, 10);
    layout->addWidget(m_message, 1);
    layout->addWidget(m_content, 1);
    showMessage({});
}

void DetailsPanel::setActions(QWidget* actions)
{
    m_actions = actions;
    m_layout->insertWidget(1, actions);
}

void DetailsPanel::setMoreActions(QWidget* actions)
{
    m_moreActions = actions;
    m_scrollLayout->insertWidget(m_scrollLayout->count() - 1, actions);
}

void DetailsPanel::setCommonActions(QWidget* actions)
{
    m_commonActions = actions;
    m_scrollLayout->insertWidget(m_scrollLayout->count() - 1, actions);
}

void DetailsPanel::setBody(QWidget* body)
{
    delete m_body;
    m_body = body;
    m_scrollLayout->insertWidget(0, body);
}

void DetailsPanel::showActions(bool several)
{
    if (m_actions != nullptr) {
        m_actions->setVisible(!several);
    }
    if (m_moreActions != nullptr) {
        m_moreActions->setVisible(!several);
    }
    if (m_commonActions != nullptr) {
        m_commonActions->setVisible(several);
    }
    m_line->setVisible(!several);
    m_actionsLine->setVisible((several ? m_commonActions : m_moreActions) != nullptr);
    m_message->hide();
    m_content->show();
}

void DetailsPanel::showMessage(const QString& message)
{
    m_message->setText(
        QStringLiteral("<span style='color: %1'>%2</span>").arg(cssColor(palette().color(QPalette::Text), 0.5), message.toHtmlEscaped()));
    m_message->show();
    m_content->hide();
}

void DetailsPanel::showDetails(const Details& details)
{
    const qreal ratio = devicePixelRatioF();
    const QString title = InfoFrame::renderColorCodes(details.title);
    if (title != m_title->text()) {
        m_scroll->verticalScrollBar()->setValue(0);
    }
    m_icon->setPixmap(details.icon.pixmap(QSize(s_iconSize, s_iconSize), ratio));
    m_icon->setAlignment(Qt::AlignCenter);
    m_icon->show();
    m_title->setText(title);

    m_badge->setVisible(details.versionType.has_value());
    if (details.versionType.has_value()) {
        constexpr int size = VersionBadge::Size;
        QPixmap badge(QSize(size, size) * ratio);
        badge.setDevicePixelRatio(ratio);
        badge.fill(Qt::transparent);
        QPainter painter(&badge);
        painter.setRenderHint(QPainter::Antialiasing);
        VersionBadge::paint(painter, QRectF(0, 0, size, size), details.versionType.value(), font());
        painter.end();
        m_badge->setPixmap(badge);
        m_badge->setToolTip(details.versionType->toString());
    }
    m_subtitle->setVisible(!details.subtitle.isEmpty());
    m_subtitle->setText(breakable(details.subtitle));

    m_notice->setVisible(!details.notice.isEmpty());
    m_notice->setText(QStringLiteral("<span style='color: %1'>%2</span>")
                          .arg((details.noticeIsWarning ? ModernStyle::Danger : ModernStyle::accentLine()).name(), details.notice));

    auto* body = new QWidget();
    auto* layout = new QVBoxLayout(body);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(14);
    if (!details.description.isEmpty()) {
        auto* description = wrappedLabel(body);
        description->setTextFormat(Qt::RichText);
        description->setTextInteractionFlags(Qt::TextBrowserInteraction);
        description->setText(InfoFrame::renderColorCodes(details.description.trimmed()));
        layout->addWidget(description);
    }
    QString table;
    const QString nameColor = cssColor(palette().color(QPalette::Text), 0.6);
    for (const auto& [name, value] : details.facts) {
        if (!value.isEmpty()) {
            table += QStringLiteral(
                         "<tr><td width='104' style='color: %1; padding-bottom: 7px'>%2</td><td style='padding-bottom: 7px'>%3</td></tr>")
                         .arg(nameColor, name.toHtmlEscaped(), value);
        }
    }
    auto* facts = wrappedLabel(body);
    facts->setTextFormat(Qt::RichText);
    facts->setText(QStringLiteral("<table width='100%' cellspacing='0' cellpadding='0'>") + table + QStringLiteral("</table>"));
    layout->addWidget(facts);
    setBody(body);

    showActions(false);
}

void DetailsPanel::showSeveral(const QString& title, const QList<std::pair<QIcon, QString>>& items)
{
    m_icon->hide();
    m_title->setText(title.toHtmlEscaped());
    m_badge->hide();
    m_subtitle->hide();
    m_notice->hide();

    auto* body = new QWidget();
    auto* layout = new QVBoxLayout(body);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);
    for (const auto& [icon, name] : items.first(qMin(items.size(), s_maximumItems))) {
        auto* row = new QHBoxLayout();
        row->setSpacing(10);
        auto* picture = new QLabel(body);
        picture->setFixedSize(28, 28);
        picture->setAlignment(Qt::AlignCenter);
        picture->setPixmap(icon.pixmap(QSize(28, 28), devicePixelRatioF()));
        auto* label = wrappedLabel(body);
        label->setText(breakable(name));
        row->addWidget(picture);
        row->addWidget(label, 1);
        layout->addLayout(row);
    }
    if (items.size() > s_maximumItems) {
        layout->addWidget(new QLabel(tr("and %n more", "", static_cast<int>(items.size() - s_maximumItems)), body));
    }
    setBody(body);

    showActions(true);
}

QString DetailsPanel::breakable(const QString& text)
{
    QString result;
    for (const QChar c : text) {
        result += QString(c).toHtmlEscaped();
        if (c == QLatin1Char('-') || c == QLatin1Char('_') || c == QLatin1Char('.') || c == QLatin1Char('+')) {
            result += QChar(0x200B);
        }
    }
    return result;
}

DetailsSplitter::DetailsSplitter(QWidget* list, DetailsPanel* panel, QWidget* parent) : QSplitter(Qt::Horizontal, parent)
{
    setChildrenCollapsible(false);
    setHandleWidth(12);
    list->setMinimumWidth(260);
    addWidget(list);
    addWidget(panel);
    setStretchFactor(0, 1);
    setStretchFactor(1, 0);
    connect(this, &QSplitter::splitterMoved, this, [this] { APPLICATION->settings()->set(s_widthSetting, sizes().last()); });
}

void DetailsSplitter::showEvent(QShowEvent* event)
{
    QSplitter::showEvent(event);
    // it may have been changed in another page
    const int panelWidth = APPLICATION->settings()->get(s_widthSetting).toInt();
    setSizes({ qMax(width() - handleWidth() - panelWidth, 1), panelWidth });
}

QSplitterHandle* DetailsSplitter::createHandle()
{
    return new GripHandle(this);
}

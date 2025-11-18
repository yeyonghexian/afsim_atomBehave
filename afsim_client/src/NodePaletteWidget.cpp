#include "afsim_client/NodePaletteWidget.hpp"

#include <QtCore/QJsonDocument>
#include <QtCore/QMimeData>
#include <QtCore/QVariant>
#include <QtGui/QMouseEvent>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QTreeWidgetItem>

namespace afsim
{
namespace
{
QString categoryLabel(NodeCategory category)
{
    switch (category)
    {
    case NodeCategory::Time:
        return QObject::tr("时间节点");
    case NodeCategory::Condition:
        return QObject::tr("条件节点");
    case NodeCategory::Action:
        return QObject::tr("原子行为节点");
    }
    return QObject::tr("未知");
}
} // namespace

NodePaletteWidget::NodePaletteWidget(QWidget *parent)
    : QTreeWidget(parent)
{
    setColumnCount(1);
    header()->hide();
    setSelectionMode(QAbstractItemView::SingleSelection);
    setDragEnabled(true);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setIndentation(12);
    qRegisterMetaType<NodeDefinition>("afsim::NodeDefinition");
}

void NodePaletteWidget::setResource(const PlatformResource &resource)
{
    m_resource = resource;
    rebuild();
}

QStringList NodePaletteWidget::mimeTypes() const
{
    return {QString::fromUtf8(kNodeMimeType)};
}

QMimeData *NodePaletteWidget::mimeData(const QList<QTreeWidgetItem *> items) const
{
    if (items.isEmpty())
    {
        return nullptr;
    }

    auto variant = items.first()->data(0, Qt::UserRole);
    if (!variant.canConvert<NodeDefinition>())
    {
        return nullptr;
    }

    auto definition = variant.value<NodeDefinition>();
    QJsonDocument doc(nodeDefinitionToJson(definition));

    auto *mimeData = new QMimeData();
    mimeData->setData(QString::fromUtf8(kNodeMimeType), doc.toJson(QJsonDocument::Compact));
    return mimeData;
}

void NodePaletteWidget::mouseDoubleClickEvent(QMouseEvent *event)
{
    auto *item = itemAt(event->pos());
    if (item)
    {
        auto variant = item->data(0, Qt::UserRole);
        if (variant.canConvert<NodeDefinition>())
        {
            emit nodeDefinitionRequested(variant.value<NodeDefinition>());
        }
    }

    QTreeWidget::mouseDoubleClickEvent(event);
}

void NodePaletteWidget::rebuild()
{
    clear();

    auto addCategory = [&](NodeCategory category) {
        auto *parentItem = new QTreeWidgetItem(this);
        parentItem->setText(0, categoryLabel(category));
        parentItem->setExpanded(true);

        const auto defs = m_resource.nodes(category);
        for (const auto &definition : defs)
        {
            auto *child = new QTreeWidgetItem(parentItem);
            child->setText(0, definition.display);
            child->setToolTip(0, definition.id);
            child->setData(0, Qt::UserRole, QVariant::fromValue(definition));
        }
    };

    addCategory(NodeCategory::Time);
    addCategory(NodeCategory::Condition);
    addCategory(NodeCategory::Action);
}

} // namespace afsim

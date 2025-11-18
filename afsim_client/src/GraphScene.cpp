#include "afsim_client/GraphScene.hpp"

#include <QtCore/QMimeData>
#include <QtCore/QPointer>
#include <QtGui/QBrush>
#include <QtGui/QPen>
#include <QtWidgets/QGraphicsRectItem>
#include <QtWidgets/QGraphicsLineItem>
#include <QtWidgets/QGraphicsSceneDragDropEvent>
#include <QtWidgets/QGraphicsSceneMouseEvent>
#include <QtWidgets/QGraphicsTextItem>
#include <QtWidgets/QGraphicsView>

namespace afsim
{
namespace
{
constexpr qreal kNodeWidth = 170.0;
constexpr qreal kNodeHeight = 70.0;
const QPen kConnectionPen(QColor(220, 220, 220), 2.0);

QColor nodeColor(NodeCategory category)
{
    switch (category)
    {
    case NodeCategory::Start:
        return QColor(46, 125, 50);  // 深绿色
    case NodeCategory::End:
        return QColor(198, 40, 40);  // 深红色
    case NodeCategory::Time:
        return QColor(63, 81, 181);
    case NodeCategory::Condition:
        return QColor(255, 152, 0);
    case NodeCategory::Action:
        return QColor(76, 175, 80);
    }
    return QColor(96, 96, 96);
}

} // namespace

class GraphNodeGraphicsItem : public QGraphicsRectItem
{
public:
    GraphNodeGraphicsItem(GraphScene *scene, const QUuid &nodeId)
        : QGraphicsRectItem(QRectF(0, 0, kNodeWidth, kNodeHeight))
        , m_scene(scene)
        , m_nodeId(nodeId)
    {
        setBrush(QBrush(QColor(32, 32, 32)));
        setPen(QPen(QColor(180, 180, 180), 1.5));
        setFlag(QGraphicsItem::ItemIsMovable, true);
        setFlag(QGraphicsItem::ItemIsSelectable, true);
        setFlag(QGraphicsItem::ItemSendsGeometryChanges, true);
    }

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant &value) override
    {
        if (change == QGraphicsItem::ItemPositionHasChanged && m_scene)
        {
            m_scene->refreshConnectionLines(m_nodeId);
            m_scene->notifyChange();
        }
        return QGraphicsRectItem::itemChange(change, value);
    }

private:
    GraphScene *m_scene{nullptr};
    QUuid m_nodeId;
};

GraphScene::GraphScene(QObject *parent)
    : QGraphicsScene(parent)
{
    setItemIndexMethod(QGraphicsScene::NoIndex);
    setSceneRect(-2000, -2000, 4000, 4000);
    setBackgroundBrush(QColor(20, 20, 20));
}

void GraphScene::setResource(const PlatformResource &resource)
{
    m_resource = resource;
    m_hasResource = true;
    clearGraph();
    emit statusMessage(QStringLiteral("资源载入成功：%1").arg(resource.platformName()));
}

QUuid GraphScene::addNode(const NodeDefinition &definition, QPointF position)
{
    if (!m_hasResource)
    {
        emit statusMessage(QStringLiteral("请先加载资源"));
        return {};
    }

    QUuid id = QUuid::createUuid();

    auto *rect = new GraphNodeGraphicsItem(this, id);
    rect->setBrush(nodeColor(definition.category));
    addItem(rect);
    rect->setPos(position);

    auto *label = new QGraphicsTextItem(definition.display, rect);
    label->setDefaultTextColor(Qt::white);
    auto labelRect = label->boundingRect();
    label->setPos((kNodeWidth - labelRect.width()) / 2.0, (kNodeHeight - labelRect.height()) / 2.0);

    NodeVisual visual;
    visual.definition = definition;
    visual.rect = rect;
    visual.label = label;

    m_nodes.insert(id, visual);
    m_nodeOrder.append(id);
    m_itemIndex.insert(rect, id);
    m_itemIndex.insert(label, id);

    emit statusMessage(QStringLiteral("已添加节点：%1").arg(definition.display));
    notifyChange();
    return id;
}

bool GraphScene::addConnection(const QUuid &from, const QUuid &to)
{
    if (!m_nodes.contains(from) || !m_nodes.contains(to) || from == to)
    {
        return false;
    }

    for (const auto &connection : m_connections)
    {
        if (connection.from == from && connection.to == to)
        {
            emit statusMessage(QStringLiteral("已存在相同连线"));
            return false;
        }
    }

    const auto &sourceDef = m_nodes.value(from).definition;
    const auto &targetDef = m_nodes.value(to).definition;

    QString error;
    if (!checkConnectionRules(sourceDef, targetDef, &error))
    {
        emit statusMessage(error);
        return false;
    }

    auto lineItem = addLine(QLineF(), kConnectionPen);
    lineItem->setZValue(-1);
    lineItem->setFlag(QGraphicsItem::ItemIsSelectable, true);

    ConnectionVisual visual;
    visual.id = QUuid::createUuid();
    visual.from = from;
    visual.to = to;
    visual.line = lineItem;

    m_connections.push_back(visual);

    refreshConnectionLines(from);
    refreshConnectionLines(to);
    emit statusMessage(QStringLiteral("连线成功：%1 -> %2").arg(sourceDef.display, targetDef.display));
    notifyChange();
    return true;
}

void GraphScene::deleteNode(const QUuid &nodeId)
{
    if (!m_nodes.contains(nodeId))
    {
        return;
    }

    for (int i = m_connections.size() - 1; i >= 0; --i)
    {
        if (m_connections[i].from == nodeId || m_connections[i].to == nodeId)
        {
            removeConnectionAt(i);
        }
    }

    const auto visual = m_nodes.take(nodeId);
    m_itemIndex.remove(visual.rect);
    if (visual.label)
    {
        m_itemIndex.remove(visual.label);
    }
    delete visual.rect;

    m_nodeOrder.removeAll(nodeId);

    if (m_connectionStartId == nodeId)
    {
        m_connectionStartId = QUuid();
    }

    notifyChange();
}

void GraphScene::clearGraph()
{
    QGraphicsScene::clear();
    m_connections.clear();
    m_nodes.clear();
    m_itemIndex.clear();
    m_nodeOrder.clear();
    m_connectionStartId = QUuid();
    notifyChange();
}

QVector<GraphScene::NodeEntry> GraphScene::nodeEntries() const
{
    QVector<NodeEntry> entries;
    entries.reserve(m_nodes.size());
    for (const auto &id : m_nodeOrder)
    {
        if (!m_nodes.contains(id))
        {
            continue;
        }
        const auto &visual = m_nodes.value(id);
        NodeEntry entry;
        entry.id = id;
        entry.definition = visual.definition;
        entry.position = visual.rect->pos();
        entries.push_back(entry);
    }
    return entries;
}

QVector<GraphScene::ConnectionEntry> GraphScene::connectionEntries() const
{
    QVector<ConnectionEntry> entries;
    entries.reserve(m_connections.size());
    for (const auto &connection : m_connections)
    {
        ConnectionEntry entry;
        entry.id = connection.id;
        entry.from = connection.from;
        entry.to = connection.to;
        entries.push_back(entry);
    }
    return entries;
}

std::optional<NodeDefinition> GraphScene::definition(const QUuid &id) const
{
    if (m_nodes.contains(id))
    {
        return m_nodes.value(id).definition;
    }
    return std::nullopt;
}

bool GraphScene::validate(QStringList *errors) const
{
    QStringList localErrors;
    QStringList *err = errors ? errors : &localErrors;

    if (!m_hasResource)
    {
        err->append(QStringLiteral("请先加载平台资源"));
        return false;
    }

    // 检查是否有开始和结束节点
    QUuid startNodeId;
    QUuid endNodeId;
    bool hasTimeNode = false;
    
    for (auto it = m_nodes.constBegin(); it != m_nodes.constEnd(); ++it)
    {
        const QUuid &nodeId = it.key();
        const NodeVisual &node = it.value();
        
        if (node.definition.category == NodeCategory::Start)
        {
            startNodeId = nodeId;
        }
        else if (node.definition.category == NodeCategory::End)
        {
            endNodeId = nodeId;
        }
        else if (node.definition.category == NodeCategory::Time)
        {
            hasTimeNode = true;
        }
    }

    if (startNodeId.isNull())
    {
        err->append(QStringLiteral("必须有一个开始节点"));
    }

    if (endNodeId.isNull())
    {
        err->append(QStringLiteral("必须有一个结束节点"));
    }

    if (!hasTimeNode)
    {
        err->append(QStringLiteral("至少需要一个时间节点"));
    }

    // 检查开始节点后面是否接Time节点
    if (!startNodeId.isNull())
    {
        bool hasTimeAfterStart = false;
        for (const auto &connection : m_connections)
        {
            if (connection.from == startNodeId)
            {
                const auto &target = m_nodes.value(connection.to).definition;
                if (target.category == NodeCategory::Time)
                {
                    hasTimeAfterStart = true;
                    break;
                }
                else
                {
                    err->append(QStringLiteral("开始节点后面必须连接时间节点"));
                }
            }
        }
        if (!hasTimeAfterStart && !startNodeId.isNull())
        {
            bool hasOutgoing = false;
            for (const auto &connection : m_connections)
            {
                if (connection.from == startNodeId)
                {
                    hasOutgoing = true;
                    break;
                }
            }
            if (!hasOutgoing)
            {
                err->append(QStringLiteral("开始节点必须连接到时间节点"));
            }
        }
    }

    // 检查结束节点前面是否是Time节点
    if (!endNodeId.isNull())
    {
        bool hasTimeBeforeEnd = false;
        for (const auto &connection : m_connections)
        {
            if (connection.to == endNodeId)
            {
                const auto &source = m_nodes.value(connection.from).definition;
                if (source.category == NodeCategory::Time)
                {
                    hasTimeBeforeEnd = true;
                }
                else
                {
                    err->append(QStringLiteral("结束节点前面必须是时间节点"));
                }
            }
        }
        if (!hasTimeBeforeEnd && !endNodeId.isNull())
        {
            bool hasIncoming = false;
            for (const auto &connection : m_connections)
            {
                if (connection.to == endNodeId)
                {
                    hasIncoming = true;
                    break;
                }
            }
            if (!hasIncoming)
            {
                err->append(QStringLiteral("结束节点必须有时间节点连接到它"));
            }
        }
    }

    bool ok = err->isEmpty();

    for (const auto &connection : m_connections)
    {
        const auto &source = m_nodes.value(connection.from).definition;
        const auto &target = m_nodes.value(connection.to).definition;
        if (!checkConnectionRules(source, target))
        {
            err->append(QStringLiteral("节点 %1 无法连接至 %2").arg(source.display, target.display));
            ok = false;
        }
    }

    return ok;
}

QPointF GraphScene::suggestedDropPosition() const
{
    if (!m_nodeOrder.isEmpty() && m_nodes.contains(m_nodeOrder.last()))
    {
        auto lastPos = m_nodes.value(m_nodeOrder.last()).rect->pos();
        return lastPos + QPointF(40.0, 40.0);
    }
    return defaultDropPosition();
}

void GraphScene::dragEnterEvent(QGraphicsSceneDragDropEvent *event)
{
    if (nodeFromMimeData(event->mimeData()))
    {
        event->acceptProposedAction();
        return;
    }
    QGraphicsScene::dragEnterEvent(event);
}

void GraphScene::dragMoveEvent(QGraphicsSceneDragDropEvent *event)
{
    if (nodeFromMimeData(event->mimeData()))
    {
        event->acceptProposedAction();
        return;
    }
    QGraphicsScene::dragMoveEvent(event);
}

void GraphScene::dropEvent(QGraphicsSceneDragDropEvent *event)
{
    auto definition = nodeFromMimeData(event->mimeData());
    if (definition)
    {
        addNode(*definition, event->scenePos());
        event->acceptProposedAction();
        return;
    }
    QGraphicsScene::dropEvent(event);
}

void GraphScene::mousePressEvent(QGraphicsSceneMouseEvent *event)
{
    auto *item = itemAt(event->scenePos(), QTransform());
    auto nodeId = nodeIdForItem(item);

    if (event->button() == Qt::RightButton && nodeId.isNull())
    {
        m_connectionStartId = QUuid();
        emit statusMessage(QStringLiteral("已取消连线"));
    }

    if (event->button() == Qt::RightButton && !nodeId.isNull())
    {
        if (m_connectionStartId.isNull())
        {
            m_connectionStartId = nodeId;
            emit statusMessage(QStringLiteral("选择目标节点完成连线"));
        }
        else if (nodeId != m_connectionStartId)
        {
            addConnection(m_connectionStartId, nodeId);
            m_connectionStartId = QUuid();
        }
        event->accept();
        return;
    }

    QGraphicsScene::mousePressEvent(event);
}

void GraphScene::mouseReleaseEvent(QGraphicsSceneMouseEvent *event)
{
    QGraphicsScene::mouseReleaseEvent(event);
}

void GraphScene::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape && !m_connectionStartId.isNull())
    {
        m_connectionStartId = QUuid();
        emit statusMessage(QStringLiteral("已取消连线"));
        event->accept();
        return;
    }

    if (event->key() == Qt::Key_Delete)
    {
        bool handled = false;
        auto selected = selectedItems();
        for (auto *item : selected)
        {
            auto nodeId = nodeIdForItem(item);
            if (!nodeId.isNull())
            {
                deleteNode(nodeId);
                handled = true;
                continue;
            }

            auto *lineItem = qgraphicsitem_cast<QGraphicsLineItem *>(item);
            if (lineItem)
            {
                for (int i = 0; i < m_connections.size(); ++i)
                {
                    if (m_connections[i].line == lineItem)
                    {
                        removeConnectionAt(i);
                        handled = true;
                        break;
                    }
                }
            }
        }
        if (handled)
        {
            notifyChange();
            event->accept();
            return;
        }
    }

    QGraphicsScene::keyPressEvent(event);
}

std::optional<NodeDefinition> GraphScene::nodeFromMimeData(const QMimeData *mime) const
{
    if (!mime || !mime->hasFormat(QString::fromUtf8(kNodeMimeType)))
    {
        return std::nullopt;
    }

    auto data = mime->data(QString::fromUtf8(kNodeMimeType));
    auto doc = QJsonDocument::fromJson(data);
    if (!doc.isObject())
    {
        return std::nullopt;
    }

    return nodeDefinitionFromJson(doc.object());
}

QUuid GraphScene::nodeIdForItem(QGraphicsItem *item) const
{
    QGraphicsItem *current = item;
    while (current)
    {
        if (m_itemIndex.contains(current))
        {
            return m_itemIndex.value(current);
        }
        current = current->parentItem();
    }
    return {};
}

void GraphScene::refreshConnectionLines(const QUuid &nodeId)
{
    for (auto &connection : m_connections)
    {
        if (connection.from != nodeId && connection.to != nodeId)
        {
            continue;
        }

        const auto &startVisual = m_nodes.value(connection.from);
        const auto &endVisual = m_nodes.value(connection.to);
        auto startCenter = startVisual.rect->sceneBoundingRect().center();
        auto endCenter = endVisual.rect->sceneBoundingRect().center();
        connection.line->setLine(QLineF(startCenter, endCenter));
    }
}

bool GraphScene::checkConnectionRules(const NodeDefinition &source,
                                      const NodeDefinition &target,
                                      QString *error) const
{
    bool allowed = source.allowedNextCategories.contains(target.category);
    if (!allowed && error)
    {
        *error = QStringLiteral("%1 不允许连接至 %2").arg(source.display, target.display);
    }
    return allowed;
}

void GraphScene::removeConnectionAt(int index)
{
    if (index < 0 || index >= m_connections.size())
    {
        return;
    }
    auto visual = m_connections.takeAt(index);
    delete visual.line;
}

QPointF GraphScene::defaultDropPosition() const
{
    if (!views().isEmpty())
    {
        auto *view = views().first();
        auto viewportCenter = view->viewport()->rect().center();
        return view->mapToScene(viewportCenter);
    }
    return QPointF(0, 0);
}

void GraphScene::notifyChange()
{
    emit graphChanged();
}

} // namespace afsim

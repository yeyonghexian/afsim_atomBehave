#pragma once

#include <optional>

#include <QtCore/QHash>
#include <QtCore/QPointF>
#include <QtCore/QUuid>
#include <QtCore/QVector>
#include <QtCore/QStringList>
#include <QtGui/QKeyEvent>
#include <QtWidgets/QGraphicsScene>

#include "afsim_client/PlatformResource.hpp"

class QGraphicsSceneDragDropEvent;
class QGraphicsSceneMouseEvent;
class QMimeData;
class QGraphicsRectItem;
class QGraphicsTextItem;
class QGraphicsLineItem;
class QGraphicsItem;

namespace afsim
{

class GraphScene : public QGraphicsScene
{
    Q_OBJECT

public:
    struct NodeEntry
    {
        QUuid id;
        NodeDefinition definition;
        QPointF position;
    };

    struct ConnectionEntry
    {
        QUuid id;
        QUuid from;
        QUuid to;
    };

public:
    explicit GraphScene(QObject *parent = nullptr);

    void setResource(const PlatformResource &resource);

    QUuid addNode(const NodeDefinition &definition, QPointF position);

    bool addConnection(const QUuid &from, const QUuid &to);

    void deleteNode(const QUuid &nodeId);

    void clearGraph();

    QVector<NodeEntry> nodeEntries() const;
    QVector<ConnectionEntry> connectionEntries() const;

    std::optional<NodeDefinition> definition(const QUuid &id) const;

    bool validate(QStringList *errors = nullptr) const;

    QPointF suggestedDropPosition() const;

Q_SIGNALS:
    void statusMessage(const QString &text);
    void graphChanged();

protected:
    void dragEnterEvent(QGraphicsSceneDragDropEvent *event) override;
    void dragMoveEvent(QGraphicsSceneDragDropEvent *event) override;
    void dropEvent(QGraphicsSceneDragDropEvent *event) override;
    void mousePressEvent(QGraphicsSceneMouseEvent *event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    struct NodeVisual
    {
        NodeDefinition definition;
        QGraphicsRectItem *rect{nullptr};
        QGraphicsTextItem *label{nullptr};
    };

    struct ConnectionVisual
    {
        QUuid id;
        QUuid from;
        QUuid to;
        QGraphicsLineItem *line{nullptr};
    };

private:
    std::optional<NodeDefinition> nodeFromMimeData(const QMimeData *mime) const;

    QUuid nodeIdForItem(QGraphicsItem *item) const;

    void refreshConnectionLines(const QUuid &nodeId);

    bool checkConnectionRules(const NodeDefinition &source, const NodeDefinition &target, QString *error = nullptr) const;

    void removeConnectionAt(int index);

    QPointF defaultDropPosition() const;

    void notifyChange();

    friend class GraphNodeGraphicsItem;

private:
    PlatformResource m_resource;
    QHash<QUuid, NodeVisual> m_nodes;
    QHash<QGraphicsItem *, QUuid> m_itemIndex;
    QVector<ConnectionVisual> m_connections;
    QVector<QUuid> m_nodeOrder;
    QUuid m_connectionStartId;
    bool m_hasResource{false};
};

} // namespace afsim

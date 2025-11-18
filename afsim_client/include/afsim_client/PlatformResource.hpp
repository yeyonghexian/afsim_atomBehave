#pragma once

#include <optional>

#include <QtCore/QFile>
#include <QtCore/QHash>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QMetaType>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVector>

namespace afsim
{

inline constexpr char kNodeMimeType[] = "application/x-afsim-node";

enum class NodeCategory
{
    Start,
    End,
    Time,
    Condition,
    Action
};

QString nodeCategoryToString(NodeCategory category);

NodeCategory nodeCategoryFromString(const QString &value, bool *ok = nullptr);

struct VariableDefinition
{
    QString type;
    QString name;
    QString value;
};

struct ActionDefinition
{
    QString id;
    QString signature;
    QString body;
};

struct NodeDefinition
{
    QString id;
    QString display;
    NodeCategory category;
    double evaluationInterval{10.0};
    QString expression;     // For condition nodes
    QString actionInvoke;   // For action nodes
    QString defaultTarget;  // optional pre-defined target state
    QVector<NodeCategory> allowedNextCategories;
};

QJsonObject nodeDefinitionToJson(const NodeDefinition &definition);

NodeDefinition nodeDefinitionFromJson(const QJsonObject &object);

class PlatformResource
{
public:
    bool loadFromFile(QString const &path, QString *errorString = nullptr);

    QString platformName() const { return m_platformName; }

    QVector<NodeDefinition> nodes(NodeCategory category) const;

    static NodeDefinition startNode();
    static NodeDefinition endNode();

    QVector<VariableDefinition> variables() const { return m_variables; }

    QVector<ActionDefinition> actions() const { return m_actions; }

    std::optional<NodeDefinition> definitionById(QString const &id) const;

private:
    void clear();

private:
    QString m_platformName;
    QVector<NodeDefinition> m_startNodes;
    QVector<NodeDefinition> m_endNodes;
    QVector<NodeDefinition> m_timeNodes;
    QVector<NodeDefinition> m_conditionNodes;
    QVector<NodeDefinition> m_actionNodes;
    QVector<VariableDefinition> m_variables;
    QVector<ActionDefinition> m_actions;
    QHash<QString, NodeDefinition> m_definitionIndex;
};

} // namespace afsim

Q_DECLARE_METATYPE(afsim::NodeDefinition)

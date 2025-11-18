#include "afsim_client/PlatformResource.hpp"

#include <QtCore/QJsonValue>
#include <QtCore/QRegularExpression>
#include <QtCore/QTextStream>

namespace afsim
{
namespace
{
static const QHash<QString, NodeCategory> kCategoryLookup = {
    {QStringLiteral("start"), NodeCategory::Start},
    {QStringLiteral("end"), NodeCategory::End},
    {QStringLiteral("time"), NodeCategory::Time},
    {QStringLiteral("condition"), NodeCategory::Condition},
    {QStringLiteral("action"), NodeCategory::Action},
};

static QStringList stringListFromJson(const QJsonValue &value)
{
    QStringList result;
    if (value.isArray())
    {
        auto array = value.toArray();
        for (auto entry : array)
        {
            result << entry.toString();
        }
    }
    else if (value.isString())
    {
        result << value.toString();
    }
    return result;
}

static QVector<NodeCategory> parseAllowedCategories(const QJsonValue &val)
{
    QVector<NodeCategory> categories;
    auto strings = stringListFromJson(val);
    for (const auto &str : strings)
    {
        bool ok = false;
        auto category = nodeCategoryFromString(str, &ok);
        if (ok)
        {
            categories.push_back(category);
        }
    }
    if (categories.isEmpty())
    {
        categories = {NodeCategory::Time, NodeCategory::Condition, NodeCategory::Action};
    }
    return categories;
}

} // namespace

QJsonObject nodeDefinitionToJson(const NodeDefinition &definition)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("id"), definition.id);
    obj.insert(QStringLiteral("display"), definition.display);
    obj.insert(QStringLiteral("category"), nodeCategoryToString(definition.category));
    obj.insert(QStringLiteral("evaluationInterval"), definition.evaluationInterval);
    obj.insert(QStringLiteral("expression"), definition.expression);
    obj.insert(QStringLiteral("actionInvoke"), definition.actionInvoke);
    obj.insert(QStringLiteral("defaultTarget"), definition.defaultTarget);

    QJsonArray allowedArray;
    for (auto category : definition.allowedNextCategories)
    {
        allowedArray.push_back(nodeCategoryToString(category));
    }
    obj.insert(QStringLiteral("allowedNext"), allowedArray);

    return obj;
}

NodeDefinition nodeDefinitionFromJson(const QJsonObject &object)
{
    NodeDefinition def;
    def.id = object.value(QStringLiteral("id")).toString();
    def.display = object.value(QStringLiteral("display")).toString(def.id);
    bool ok = false;
    def.category = nodeCategoryFromString(object.value(QStringLiteral("category")).toString(), &ok);
    if (!ok)
    {
        def.category = NodeCategory::Time;
    }
    def.evaluationInterval = object.value(QStringLiteral("evaluationInterval")).toDouble(def.evaluationInterval);
    def.expression = object.value(QStringLiteral("expression")).toString();
    def.actionInvoke = object.value(QStringLiteral("actionInvoke")).toString();
    def.defaultTarget = object.value(QStringLiteral("defaultTarget")).toString();
    def.allowedNextCategories = parseAllowedCategories(object.value(QStringLiteral("allowedNext")));
    return def;
}

QString nodeCategoryToString(NodeCategory category)
{
    switch (category)
    {
    case NodeCategory::Start:
        return QStringLiteral("start");
    case NodeCategory::End:
        return QStringLiteral("end");
    case NodeCategory::Time:
        return QStringLiteral("time");
    case NodeCategory::Condition:
        return QStringLiteral("condition");
    case NodeCategory::Action:
        return QStringLiteral("action");
    }
    return QStringLiteral("unknown");
}

NodeCategory nodeCategoryFromString(const QString &value, bool *ok)
{
    auto normalized = value.trimmed().toLower();
    if (kCategoryLookup.contains(normalized))
    {
        if (ok)
        {
            *ok = true;
        }
        return kCategoryLookup.value(normalized);
    }
    if (ok)
    {
        *ok = false;
    }
    return NodeCategory::Time;
}

bool PlatformResource::loadFromFile(QString const &path, QString *errorString)
{
    clear();

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
    {
        if (errorString)
        {
            *errorString = QStringLiteral("无法打开资源文件: %1").arg(path);
        }
        return false;
    }

    const auto document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject())
    {
        if (errorString)
        {
            *errorString = QStringLiteral("JSON 格式错误");
        }
        return false;
    }

    const auto root = document.object();
    //m_platformName = root.value(QStringLiteral("platform")).toString(QStringLiteral("未命名平台"));
    m_platformName = root.value(QStringLiteral("platform")).toString();

    const auto variables = root.value(QStringLiteral("variables")).toArray();
    for (auto entry : variables)
    {
        auto obj = entry.toObject();
        VariableDefinition variable;
        variable.type = obj.value(QStringLiteral("type")).toString(QStringLiteral("double"));
        variable.name = obj.value(QStringLiteral("name")).toString();
        variable.value = obj.value(QStringLiteral("value")).toString();
        if (!variable.name.isEmpty())
        {
            m_variables.push_back(variable);
        }
    }

    const auto actions = root.value(QStringLiteral("actions")).toArray();
    for (auto entry : actions)
    {
        auto obj = entry.toObject();
        ActionDefinition action;
        action.id = obj.value(QStringLiteral("id")).toString();
        action.signature = obj.value(QStringLiteral("signature")).toString();
        if (action.signature.isEmpty())
        {
            action.signature = QString("script bool %1()").arg(action.id);
        }
        auto bodyValue = obj.value(QStringLiteral("body"));
        if (bodyValue.isArray())
        {
            QStringList lines;
            for (auto lineValue : bodyValue.toArray())
            {
                lines << lineValue.toString();
            }
            action.body = lines.join('\n');
        }
        else
        {
            action.body = bodyValue.toString();
        }
        if (!action.id.isEmpty())
        {
            m_actions.push_back(action);
        }
    }

    const auto nodes = root.value(QStringLiteral("nodes")).toObject();

    auto loadCategory = [&](const QString &key, NodeCategory category, QVector<NodeDefinition> &storage) {
        const auto arr = nodes.value(key).toArray();
        for (auto entry : arr)
        {
            auto obj = entry.toObject();
            NodeDefinition def;
            def.id = obj.value(QStringLiteral("id")).toString();
            def.display = obj.value(QStringLiteral("display")).toString(def.id);
            def.category = category;
            def.evaluationInterval = obj.value(QStringLiteral("evaluationInterval")).toDouble(def.evaluationInterval);
            def.expression = obj.value(QStringLiteral("expression")).toString();
            def.actionInvoke = obj.value(QStringLiteral("actionInvoke")).toString();
            def.defaultTarget = obj.value(QStringLiteral("defaultTarget")).toString();
            def.allowedNextCategories = parseAllowedCategories(obj.value(QStringLiteral("allowedNext")));
            if (def.id.isEmpty())
            {
                continue;
            }
            storage.push_back(def);
            m_definitionIndex.insert(def.id, def);
        }
    };

    loadCategory(QStringLiteral("time"), NodeCategory::Time, m_timeNodes);
    loadCategory(QStringLiteral("condition"), NodeCategory::Condition, m_conditionNodes);
    loadCategory(QStringLiteral("action"), NodeCategory::Action, m_actionNodes);

    if (m_definitionIndex.isEmpty())
    {
        if (errorString)
        {
            *errorString = QStringLiteral("未找到任何节点定义");
        }
        return false;
    }

    // 添加内置的开始和结束节点
    auto start = startNode();
    auto end = endNode();
    m_startNodes = {start};
    m_endNodes = {end};
    m_definitionIndex.insert(start.id, start);
    m_definitionIndex.insert(end.id, end);

    return true;
}

NodeDefinition PlatformResource::startNode()
{
    NodeDefinition def;
    def.id = QStringLiteral("__builtin_start");
    def.display = QStringLiteral("开始");
    def.category = NodeCategory::Start;
    def.evaluationInterval = 0.0;
    def.allowedNextCategories = {NodeCategory::Time};
    return def;
}

NodeDefinition PlatformResource::endNode()
{
    NodeDefinition def;
    def.id = QStringLiteral("__builtin_end");
    def.display = QStringLiteral("结束");
    def.category = NodeCategory::End;
    def.evaluationInterval = 0.0;
    def.allowedNextCategories = {};
    return def;
}

QVector<NodeDefinition> PlatformResource::nodes(NodeCategory category) const
{
    switch (category)
    {
    case NodeCategory::Start:
        return m_startNodes;
    case NodeCategory::End:
        return m_endNodes;
    case NodeCategory::Time:
        return m_timeNodes;
    case NodeCategory::Condition:
        return m_conditionNodes;
    case NodeCategory::Action:
        return m_actionNodes;
    }
    return {};
}

std::optional<NodeDefinition> PlatformResource::definitionById(QString const &id) const
{
    if (m_definitionIndex.contains(id))
    {
        return m_definitionIndex.value(id);
    }
    return std::nullopt;
}

void PlatformResource::clear()
{
    m_platformName.clear();
    m_startNodes.clear();
    m_endNodes.clear();
    m_timeNodes.clear();
    m_conditionNodes.clear();
    m_actionNodes.clear();
    m_variables.clear();
    m_actions.clear();
    m_definitionIndex.clear();
}

} // namespace afsim

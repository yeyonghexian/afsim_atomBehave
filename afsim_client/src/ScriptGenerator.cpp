#include "afsim_client/ScriptGenerator.hpp"

#include <QtCore/QStringBuilder>

namespace afsim
{
namespace
{
QString indentText(const QString &text, int spaces)
{
    QString indent(spaces, ' ');
    QString normalized = text;
    normalized.replace('\r', "");
    QStringList lines = normalized.split('\n', Qt::KeepEmptyParts);

    QString result;
    for (const auto &line : lines)
    {
        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty())
        {
            continue;
        }
        result += indent + trimmed + '\n';
    }
    return result;
}

QVector<GraphScene::ConnectionEntry> outgoingConnections(const QVector<GraphScene::ConnectionEntry> &connections,
                                                          const QUuid &from)
{
    QVector<GraphScene::ConnectionEntry> result;
    for (const auto &connection : connections)
    {
        if (connection.from == from)
        {
            result.push_back(connection);
        }
    }
    return result;
}

QStringList resolveNextTimeStates(const QUuid &nodeId,
                                  const QVector<GraphScene::ConnectionEntry> &connections,
                                  const GraphScene &scene)
{
    QStringList states;
    const auto outgoing = outgoingConnections(connections, nodeId);
    for (const auto &connection : outgoing)
    {
        auto target = scene.definition(connection.to);
        if (target && target->category == NodeCategory::Time)
        {
            states << target->id;
        }
    }
    states.removeDuplicates();
    return states;
}

QString normalizeReturnLine(const QString &line, const QString &fallback)
{
    QString trimmed = line.trimmed();
    if (trimmed.isEmpty())
    {
        trimmed = fallback;
    }
    if (!trimmed.startsWith(QStringLiteral("return")))
    {
        trimmed = QStringLiteral("return ") + trimmed;
    }
    if (!trimmed.endsWith(QLatin1Char(';')))
    {
        trimmed += QLatin1Char(';');
    }
    return trimmed;
}

QString sanitizeExpression(const QString &expr)
{
    QString trimmed = expr.trimmed();
    if (trimmed.startsWith(QStringLiteral("return"), Qt::CaseInsensitive))
    {
        trimmed = trimmed.mid(QStringLiteral("return").size()).trimmed();
    }
    if (trimmed.endsWith(QLatin1Char(';')))
    {
        trimmed.chop(1);
    }
    return trimmed.trimmed();
}

} // namespace

bool ScriptGenerator::generate(const GraphScene &scene,
                               const PlatformResource &resource,
                               QString *output,
                               QStringList *errors) const
{
    if (!output)
    {
        return false;
    }

    QStringList localErrors;
    QStringList *err = errors ? errors : &localErrors;

    if (!scene.validate(err))
    {
        return false;
    }

    QString buffer;
    QTextStream stream(&buffer);

    stream << buildVariablesSection(resource) << '\n';
    stream << buildActionsSection(resource);
    stream << buildStatesSection(scene);

    *output = buffer;
    return true;
}

QString ScriptGenerator::buildVariablesSection(const PlatformResource &resource) const
{
    QString section;
    QTextStream ts(&section);

    ts << "script_variables\n";
    const auto vars = resource.variables();
    if (vars.isEmpty())
    {
        ts << "    // 无脚本变量\n";
    }
    else
    {
        for (const auto &variable : vars)
        {
            QString value = variable.value;
            if (value.isEmpty())
            {
                value = QStringLiteral("0");
            }
            ts << "    " << variable.type << ' ' << variable.name << " = " << value << ";\n";
        }
    }
    ts << "end_script_variables\n";
    return section;
}

QString ScriptGenerator::buildActionsSection(const PlatformResource &resource) const
{
    QString section;
    QTextStream ts(&section);

    const auto acts = resource.actions();
    if (acts.isEmpty())
    {
        ts << '\n';
        return section;
    }

    for (const auto &action : acts)
    {
        ts << '\n' << action.signature << '\n';
        ts << "{\n";
        if (action.body.trimmed().isEmpty())
        {
            ts << "    return true;\n";
        }
        else
        {
            ts << indentText(action.body, 4);
        }
        ts << "}\n";
        ts << "end_script\n";
    }

    ts << '\n';
    return section;
}

QString ScriptGenerator::buildStatesSection(const GraphScene &scene) const
{
    QString section;
    QTextStream ts(&section);

    const auto nodes = scene.nodeEntries();
    const auto connections = scene.connectionEntries();

    // 只生成Time节点，开始和结束节点仅用于验证
    for (const auto &node : nodes)
    {
        if (node.definition.category != NodeCategory::Time)
        {
            continue;
        }
        ts << buildTimeNodeBlock(node, connections, scene);
    }

    return section;
}

QString ScriptGenerator::buildTimeNodeBlock(const GraphScene::NodeEntry &node,
                                            const QVector<GraphScene::ConnectionEntry> &connections,
                                            const GraphScene &scene) const
{
    QString block;
    QTextStream ts(&block);

    ts << "evaluation_interval " << node.definition.id << ' ' << node.definition.evaluationInterval << " sec\n";
    ts << "state " << node.definition.id << "\n";

    const auto outgoing = outgoingConnections(connections, node.id);
    if (outgoing.isEmpty())
    {
        ts << "  // 未配置转移\n";
    }
    else
    {
        for (const auto &connection : outgoing)
        {
            auto target = scene.definition(connection.to);
            if (!target)
            {
                continue;
            }

            switch (target->category)
            {
            case NodeCategory::Start: {
                // 不应该有连接到开始节点的情况
                break;
            }
            case NodeCategory::End: {
                // 连接到结束节点，不生成next_state
                break;
            }
            case NodeCategory::Action: {
                const auto nextStates = buildNextStatesForAction(connection.to, *target, connections, scene, node.definition.id);
                for (const auto &nextState : nextStates)
                {
                    ts << "  next_state " << nextState << "\n";
                    ts << indentText(normalizeReturnLine(target->actionInvoke, QStringLiteral("return true;")), 7);
                    ts << "  end_next_state\n";
                }
                break;
            }
            case NodeCategory::Condition: {
                ts << buildConditionTransitions(connection.to, *target, connections, scene);
                break;
            }
            case NodeCategory::Time: {
                ts << "  next_state " << target->id << "\n";
                ts << "       return true;\n";
                ts << "  end_next_state\n";
                break;
            }
            }
        }
    }

    ts << "end_state\n\n";
    return block;
}

QStringList ScriptGenerator::buildNextStatesForAction(const QUuid &actionNodeId,
                                                      const NodeDefinition &action,
                                                      const QVector<GraphScene::ConnectionEntry> &connections,
                                                      const GraphScene &scene,
                                                      const QString &fallbackState) const
{
    QStringList states = resolveNextTimeStates(actionNodeId, connections, scene);

    if (states.isEmpty() && !action.defaultTarget.isEmpty())
    {
        states << action.defaultTarget;
    }

    if (states.isEmpty())
    {
        states << fallbackState;
    }

    states.removeDuplicates();
    return states;
}

QString ScriptGenerator::buildConditionTransitions(const QUuid &conditionNodeId,
                                                   const NodeDefinition &condition,
                                                   const QVector<GraphScene::ConnectionEntry> &connections,
                                                   const GraphScene &scene) const
{
    QString block;
    QTextStream ts(&block);

    const auto expr = sanitizeExpression(condition.expression);
    const QString exprForIf = expr.isEmpty() ? QStringLiteral("false") : expr;
    const auto outgoing = outgoingConnections(connections, conditionNodeId);

    // 分离 Time 节点和 Action 节点的连接
    QVector<const GraphScene::ConnectionEntry*> timeConnections;
    QVector<const GraphScene::ConnectionEntry*> actionConnections;
    
    for (const auto &connection : outgoing)
    {
        auto target = scene.definition(connection.to);
        if (!target)
        {
            continue;
        }
        
        if (target->category == NodeCategory::Time)
        {
            timeConnections.push_back(&connection);
        }
        else if (target->category == NodeCategory::Action)
        {
            actionConnections.push_back(&connection);
        }
    }

    // 处理 Action 节点连接
    for (const auto *connection : actionConnections)
    {
        auto target = scene.definition(connection->to);
        if (!target)
        {
            continue;
        }

        const auto nextStates = buildNextStatesForAction(connection->to,
                                                        *target,
                                                        connections,
                                                        scene,
                                                        condition.defaultTarget.isEmpty() ? QString() : condition.defaultTarget);
        for (const auto &nextState : nextStates)
        {
            ts << "  next_state " << nextState << "\n";
            ts << "       if (" << exprForIf << ")\n";
            ts << "       {\n";
            ts << indentText(normalizeReturnLine(target->actionInvoke, QStringLiteral("return true;")), 11);
            ts << "       }\n";
            ts << "       return false;\n";
            ts << "  end_next_state\n";
        }
    }

    // 处理 Time 节点连接：根据连接数量决定逻辑
    if (timeConnections.size() == 1)
    {
        // 只有一个Time节点连接，直接返回条件判断结果
        auto target = scene.definition(timeConnections[0]->to);
        if (target)
        {
            ts << "  next_state " << target->id << "\n";
            if (expr.isEmpty())
            {
                ts << "       return false;\n";
            }
            else
            {
                // 如果表达式已经包含函数调用的括号，直接使用；否则添加括号
                QString returnExpr = expr;
                if (!returnExpr.contains('('))
                {
                    returnExpr = returnExpr + "()";
                }
                ts << "       return " << returnExpr << ";\n";
            }
            ts << "  end_next_state\n";
        }
    }
    else if (timeConnections.size() >= 2)
    {
        // 多个Time节点连接，第一个是true分支，第二个是false分支
        auto trueTarget = scene.definition(timeConnections[0]->to);
        auto falseTarget = scene.definition(timeConnections[1]->to);
        
        if (trueTarget)
        {
            ts << "  next_state " << trueTarget->id << "\n";
            if (expr.isEmpty())
            {
                ts << "       return false;\n";
            }
            else
            {
                QString returnExpr = expr;
                if (!returnExpr.contains('('))
                {
                    returnExpr = returnExpr + "()";
                }
                ts << "       return " << returnExpr << ";\n";
            }
            ts << "  end_next_state\n";
        }
        
        if (falseTarget)
        {
            ts << "  next_state " << falseTarget->id << "\n";
            if (expr.isEmpty())
            {
                ts << "       return true;\n";
            }
            else
            {
                QString returnExpr = expr;
                if (!returnExpr.contains('('))
                {
                    returnExpr = returnExpr + "()";
                }
                ts << "       return !(" << returnExpr << ");\n";
            }
            ts << "  end_next_state\n";
        }
        
        // 如果有更多连接，也处理它们（虽然这种情况比较少见）
        for (int i = 2; i < timeConnections.size(); ++i)
        {
            auto target = scene.definition(timeConnections[i]->to);
            if (target)
            {
                ts << "  next_state " << target->id << "\n";
                ts << "       return false;\n";
                ts << "  end_next_state\n";
            }
        }
    }

    return block;
}

} // namespace afsim

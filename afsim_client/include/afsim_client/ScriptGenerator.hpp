#pragma once

#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QTextStream>
#include <QtCore/QUuid>

#include "afsim_client/GraphScene.hpp"
#include "afsim_client/PlatformResource.hpp"

namespace afsim
{

class ScriptGenerator
{
public:
    bool generate(const GraphScene &scene,
                  const PlatformResource &resource,
                  QString *output,
                  QStringList *errors = nullptr) const;

private:
    QString buildVariablesSection(const PlatformResource &resource) const;
    QString buildActionsSection(const PlatformResource &resource) const;
    QString buildStatesSection(const GraphScene &scene) const;

    QString buildTimeNodeBlock(const GraphScene::NodeEntry &node,
                               const QVector<GraphScene::ConnectionEntry> &connections,
                               const GraphScene &scene) const;

    QStringList buildNextStatesForAction(const QUuid &actionNodeId,
                                         const NodeDefinition &action,
                                         const QVector<GraphScene::ConnectionEntry> &connections,
                                         const GraphScene &scene,
                                         const QString &fallbackState) const;

    QString buildConditionTransitions(const QUuid &conditionNodeId,
                                      const NodeDefinition &condition,
                                      const QVector<GraphScene::ConnectionEntry> &connections,
                                      const GraphScene &scene) const;
};

} // namespace afsim

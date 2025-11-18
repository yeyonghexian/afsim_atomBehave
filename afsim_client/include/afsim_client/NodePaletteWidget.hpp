#pragma once

#include <QtWidgets/QTreeWidget>

#include "afsim_client/PlatformResource.hpp"

namespace afsim
{

class NodePaletteWidget : public QTreeWidget
{
    Q_OBJECT

public:
    explicit NodePaletteWidget(QWidget *parent = nullptr);

    void setResource(const PlatformResource &resource);

Q_SIGNALS:
    void nodeDefinitionRequested(NodeDefinition definition);

protected:
    QStringList mimeTypes() const override;
    QMimeData *mimeData(const QList<QTreeWidgetItem *> items) const override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private:
    void rebuild();

private:
    PlatformResource m_resource;
};

} // namespace afsim

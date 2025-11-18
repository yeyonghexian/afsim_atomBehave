#pragma once

#include <QtWidgets/QMainWindow>

#include "afsim_client/GraphScene.hpp"
#include "afsim_client/PlatformResource.hpp"
#include "afsim_client/ScriptGenerator.hpp"

class QGraphicsView;
class QSplitter;
class QAction;
class QPushButton;

namespace afsim
{

class NodePaletteWidget;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

private Q_SLOTS:
    void onLoadResource();
    void onExportScript();
    void onGraphStatus(const QString &message);
    void onGraphChanged();
    void onAddNodeRequested(NodeDefinition definition);

private:
    void setupUi();
    void createMenus();
    void connectSignals();
    void loadInitialResource();
    bool loadResourceFile(const QString &path);
    void updateWindowTitle();
    void clearGraph();

private:
    QString m_currentResourcePath;
    PlatformResource m_resource;
    ScriptGenerator m_scriptGenerator;

    NodePaletteWidget *m_palette{nullptr};
    GraphScene *m_scene{nullptr};
    QGraphicsView *m_view{nullptr};
    QPushButton *m_runButton{nullptr};
    QAction *m_actionLoadResource{nullptr};
    QAction *m_actionExportScript{nullptr};
    QAction *m_actionClear{nullptr};
    bool m_dirty{false};
};

} // namespace afsim

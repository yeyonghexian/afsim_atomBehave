#include "afsim_client/MainWindow.hpp"

#include "afsim_client/NodePaletteWidget.hpp"

#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QStringList>
#include <QtWidgets/QAction>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QGraphicsView>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

namespace afsim
{

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setupUi();
    createMenus();
    connectSignals();
    loadInitialResource();
    updateWindowTitle();
}

void MainWindow::setupUi()
{
    resize(1200, 800);

    auto *central = new QWidget(this);
    auto *layout = new QVBoxLayout(central);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(6);

    auto *splitter = new QSplitter(Qt::Horizontal, central);
    m_palette = new NodePaletteWidget(splitter);
    m_scene = new GraphScene(splitter);
    m_view = new QGraphicsView(m_scene, splitter);
    m_view->setRenderHint(QPainter::Antialiasing);
    splitter->addWidget(m_palette);
    splitter->addWidget(m_view);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);

    layout->addWidget(splitter, 1);

    auto *buttonRow = new QHBoxLayout();
    buttonRow->addStretch();
    m_runButton = new QPushButton(QStringLiteral("导出脚本"), central);
    buttonRow->addWidget(m_runButton);
    layout->addLayout(buttonRow);

    setCentralWidget(central);

    statusBar()->showMessage(QStringLiteral("请加载资源文件"));
}

void MainWindow::createMenus()
{
    auto *fileMenu = menuBar()->addMenu(QStringLiteral("文件"));
    m_actionLoadResource = fileMenu->addAction(QStringLiteral("加载资源..."));
    m_actionExportScript = fileMenu->addAction(QStringLiteral("导出脚本..."));
    m_actionClear = fileMenu->addAction(QStringLiteral("清空画布"));
    fileMenu->addSeparator();
    fileMenu->addAction(QStringLiteral("退出"), this, &QWidget::close);

    auto *resourceMenu = menuBar()->addMenu(QStringLiteral("资源管理"));
    resourceMenu->addAction(m_actionLoadResource);
    resourceMenu->addAction(m_actionClear);
}

void MainWindow::connectSignals()
{
    connect(m_actionLoadResource, &QAction::triggered, this, &MainWindow::onLoadResource);
    connect(m_actionExportScript, &QAction::triggered, this, &MainWindow::onExportScript);
    connect(m_actionClear, &QAction::triggered, this, &MainWindow::clearGraph);
    connect(m_runButton, &QPushButton::clicked, this, &MainWindow::onExportScript);

    connect(m_palette, &NodePaletteWidget::nodeDefinitionRequested, this, &MainWindow::onAddNodeRequested);
    connect(m_scene, &GraphScene::statusMessage, this, &MainWindow::onGraphStatus);
    connect(m_scene, &GraphScene::graphChanged, this, &MainWindow::onGraphChanged);
}

void MainWindow::loadInitialResource()
{
    loadResourceFile(QStringLiteral(":/data/sample_platform.json"));
}

bool MainWindow::loadResourceFile(const QString &path)
{
    QString error;
    if (!m_resource.loadFromFile(path, &error))
    {
        //QMessageBox::warning(this, QStringLiteral("加载失败"), error);
        statusBar()->showMessage(error, 5000);
        return false;
    }

    m_currentResourcePath = path;
    m_palette->setResource(m_resource);
    m_scene->setResource(m_resource);
    m_dirty = false;

    statusBar()->showMessage(QStringLiteral("资源加载成功：%1").arg(QFileInfo(path).fileName()), 5000);
    updateWindowTitle();
    return true;
}

void MainWindow::onLoadResource()
{
    const QString startDir = QFileInfo(m_currentResourcePath).absolutePath();
    const QString filePath = QFileDialog::getOpenFileName(this,
                                                          QStringLiteral("选择平台资源"),
                                                          startDir,
                                                          QStringLiteral("JSON 资源 (*.json)"));
    if (filePath.isEmpty())
    {
        return;
    }

    loadResourceFile(filePath);
}

void MainWindow::onExportScript()
{
    QString script;
    QStringList errors;
    if (!m_scriptGenerator.generate(*m_scene, m_resource, &script, &errors))
    {
        const QString message = errors.join('\n');
        QMessageBox::warning(this, QStringLiteral("生成失败"), message.isEmpty() ? QStringLiteral("请检查图形连线是否正确") : message);
        return;
    }

    const QString targetPath = QFileDialog::getSaveFileName(this,
                                                            QStringLiteral("导出 AFSim 脚本"),
                                                            QStringLiteral("afsim_script.txt"),
                                                            QStringLiteral("Text Files (*.txt)"));
    if (targetPath.isEmpty())
    {
        return;
    }

    QFile file(targetPath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
    {
        QMessageBox::warning(this, QStringLiteral("保存失败"), QStringLiteral("无法写入 %1").arg(targetPath));
        return;
    }

    file.write(script.toUtf8());
    file.close();

    statusBar()->showMessage(QStringLiteral("脚本已导出：%1").arg(targetPath), 5000);
    m_dirty = false;
    updateWindowTitle();
}

void MainWindow::onGraphStatus(const QString &message)
{
    statusBar()->showMessage(message, 4000);
}

void MainWindow::onGraphChanged()
{
    m_dirty = true;
    updateWindowTitle();
}

void MainWindow::onAddNodeRequested(NodeDefinition definition)
{
    const QPointF pos = m_scene->suggestedDropPosition();
    m_scene->addNode(definition, pos);
}

void MainWindow::clearGraph()
{
    m_scene->clearGraph();
    m_dirty = true;
    updateWindowTitle();
}

void MainWindow::updateWindowTitle()
{
    QString title = QStringLiteral("AFSim 云子模型客户端");
    if (!m_currentResourcePath.isEmpty())
    {
        title += QStringLiteral(" - %1").arg(QFileInfo(m_currentResourcePath).fileName());
    }
    if (m_dirty)
    {
        title += QStringLiteral(" *");
    }
    setWindowTitle(title);
}

} // namespace afsim

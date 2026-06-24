#pragma once
#include <QWidget>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QLabel>
#include <QTreeWidget>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QSlider>
#include <QSpinBox>
#include <QPushButton>
#include <QTimer>
#include <functional>

#include "WfcData.hpp"
#include "WfcGenerator.hpp"

class NetworkGraphView : public QGraphicsView {
public:
    std::function<void(int)> onNodeClicked;
    explicit NetworkGraphView(QGraphicsScene* scene, QWidget* parent = nullptr);
protected:
    void mousePressEvent(QMouseEvent* event) override;
};

class WfcExplorer : public QWidget {
    Q_OBJECT
public:
    explicit WfcExplorer(QWidget* parent = nullptr);

private:
    WfcParams   m_params;
    NetworkData m_network;
    NetworkNode* m_selectedNode = nullptr;

    // Network panel
    QGraphicsScene*   m_scene     = nullptr;
    NetworkGraphView* m_graphView = nullptr;

    // Side panel
    QLabel*      m_nodeInfoLabel  = nullptr;
    QTreeWidget* m_fileTree       = nullptr;

    // WFC/GA metrics panel
    QLabel* m_gaMetricsLabel = nullptr;

    // Status bar
    QLabel* m_statusLabel = nullptr;

    // Parameter widgets
    QSpinBox* m_nodesSpin    = nullptr;
    QSlider*  m_diffSlider   = nullptr;
    QSlider*  m_rewardSlider = nullptr;
    QSlider*  m_envSlider    = nullptr;
    QSlider*  m_densSlider   = nullptr;
    QSpinBox* m_genSpin      = nullptr;

    void regenerate();
    void buildGraph();
    void fitGraph();
protected:
    void showEvent(QShowEvent* e) override;
    void showSystem(int nodeId);
    void populateTree(QTreeWidgetItem* parent, const FileNode& node);
    void updateStatus();

    static QColor   nodeColor   (NodeType t);
    static QColor   fileColor   (FileType t, bool sensitive);
    static QString  nodeTypeName(NodeType t);
    static QString  filePrefix  (FileType t, bool sensitive);
};

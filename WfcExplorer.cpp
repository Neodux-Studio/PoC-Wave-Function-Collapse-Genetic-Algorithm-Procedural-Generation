#include "WfcExplorer.hpp"
#include <QMouseEvent>
#include <QShowEvent>
#include <QGraphicsEllipseItem>
#include <QGraphicsLineItem>
#include <QGraphicsTextItem>
#include <QPen>
#include <QBrush>
#include <QFont>
#include <QPainter>
#include <QFrame>
#include <QTreeWidgetItem>
#include <QString>

// ── Dark background widget ────────────────────────────────────────────────────

class DarkBg : public QWidget {
public:
    using QWidget::QWidget;
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        QLinearGradient g(0,0,0,height());
        g.setColorAt(0.0, QColor(6,12,40));
        g.setColorAt(1.0, QColor(2,4,14));
        p.fillRect(rect(), g);
    }
};

// ── NetworkGraphView ──────────────────────────────────────────────────────────

NetworkGraphView::NetworkGraphView(QGraphicsScene* scene, QWidget* parent)
    : QGraphicsView(scene, parent) {}

void NetworkGraphView::mousePressEvent(QMouseEvent* event) {
    if (event->button()==Qt::LeftButton && onNodeClicked)
        for (QGraphicsItem* item : items(event->pos())) {
            QVariant d = item->data(0);
            if (d.isValid() && d.toInt()>=0) { onNodeClicked(d.toInt()); break; }
        }
    QGraphicsView::mousePressEvent(event);
}

// ── Style constants ───────────────────────────────────────────────────────────

static constexpr const char* TREE_CSS =
    "QTreeWidget{background:rgba(5,8,20,210);border:1px solid rgba(40,60,120,150);"
    "border-radius:6px;color:#ccccdd;font-family:monospace;font-size:12px;}"
    "QTreeWidget::item:hover{background:rgba(30,50,100,120);}"
    "QTreeWidget::item:selected{background:rgba(0,60,140,200);}";
static constexpr const char* INFO_CSS =
    "color:#aaaacc;font-size:12px;font-family:monospace;"
    "background:rgba(5,8,20,180);border-radius:6px;padding:6px;";
static constexpr const char* BTN_CSS =
    "QPushButton{color:white;background:rgba(0,80,0,220);border:1px solid #00AA44;"
    "border-radius:5px;font-size:13px;font-weight:bold;padding:4px 18px;}"
    "QPushButton:hover{background:rgba(0,120,0,255);}";
static constexpr const char* SLIDER_CSS =
    "QSlider::groove:horizontal{background:rgba(30,40,80,200);height:4px;border-radius:2px;}"
    "QSlider::handle:horizontal{background:#4466DD;width:12px;height:12px;margin:-4px 0;border-radius:6px;}"
    "QSlider::sub-page:horizontal{background:#4466DD;border-radius:2px;}";
static constexpr const char* SPIN_CSS =
    "QSpinBox{background:rgba(10,15,40,220);color:#aaaacc;border:1px solid rgba(40,60,120,160);"
    "border-radius:4px;padding:2px 6px;font-size:12px;}";
static constexpr const char* STATUS_CSS =
    "color:#556688;font-size:11px;font-family:monospace;padding:2px 8px;";
static constexpr const char* METRICS_CSS =
    "color:#8899bb;font-size:11px;font-family:monospace;"
    "background:rgba(5,8,20,160);border:1px solid rgba(40,60,100,120);"
    "border-radius:6px;padding:5px;";

// ── Color helpers ─────────────────────────────────────────────────────────────

QColor WfcExplorer::nodeColor(NodeType t) {
    switch(t) {
    case NodeType::ENTRY_POINT: return QColor(0,180,80);
    case NodeType::COMPUTER:    return QColor(30,80,180);
    case NodeType::SERVER:      return QColor(160,80,0);
    case NodeType::FIREWALL:    return QColor(180,20,20);
    case NodeType::PRINTER:     return QColor(50,130,160);
    case NodeType::CONSOLE:     return QColor(130,0,180);
    }
    return QColor(80,80,80);
}

QColor WfcExplorer::fileColor(FileType t, bool sensitive) {
    if (sensitive) return QColor(255,100,150);
    switch(t) {
    case FileType::FOLDER:          return QColor(190,190,200);
    case FileType::CORE:            return QColor(0,210,230);
    case FileType::ANTIVIRUS:       return QColor(220,60,60);
    case FileType::SUPER_ANTIVIRUS: return QColor(255,0,80);
    case FileType::SUPERVISOR:      return QColor(180,60,220);
    case FileType::ARCHIVE:         return QColor(220,180,0);
    case FileType::LOG:             return QColor(120,200,100);
    default:                        return QColor(140,140,155);
    }
}

QString WfcExplorer::nodeTypeName(NodeType t) {
    switch(t) {
    case NodeType::ENTRY_POINT: return "Entry Point";
    case NodeType::COMPUTER:    return "Computer";
    case NodeType::SERVER:      return "Server";
    case NodeType::FIREWALL:    return "Firewall";
    case NodeType::PRINTER:     return "Printer";
    case NodeType::CONSOLE:     return "Console";
    }
    return "?";
}

QString WfcExplorer::filePrefix(FileType t, bool sensitive) {
    if (sensitive) return "[SENS]";
    switch(t) {
    case FileType::CORE:            return "[CORE]";
    case FileType::ANTIVIRUS:       return "[AV]  ";
    case FileType::SUPER_ANTIVIRUS: return "[SAV] ";
    case FileType::SUPERVISOR:      return "[SV]  ";
    case FileType::ARCHIVE:         return "[ZIP] ";
    case FileType::LOG:             return "[LOG] ";
    case FileType::TEXT:            return "[TXT] ";
    case FileType::EMAIL:           return "[EML] ";
    case FileType::PICTURE:         return "[PNG] ";
    case FileType::MUSIC:           return "[MP3] ";
    case FileType::VIDEO:           return "[MP4] ";
    case FileType::FOLDER:          return "";
    default:                        return "[   ] ";
    }
}

// ── Constructor ───────────────────────────────────────────────────────────────

WfcExplorer::WfcExplorer(QWidget* parent) : QWidget(parent) {
    setMinimumSize(1280, 800);

    DarkBg* bg = new DarkBg(this);
    QVBoxLayout* rootLay = new QVBoxLayout(this);
    rootLay->setContentsMargins(0,0,0,0);
    rootLay->addWidget(bg);

    QVBoxLayout* mainLay = new QVBoxLayout(bg);
    mainLay->setContentsMargins(12,10,12,8);
    mainLay->setSpacing(8);

    // ── Top bar ────────────────────────────────────────────────────────────────
    QHBoxLayout* topBar = new QHBoxLayout;
    topBar->setSpacing(10);

    QLabel* titleLbl = new QLabel("WFC + GA  PROCEDURAL  GENERATOR  —  PoC");
    titleLbl->setStyleSheet("color:white;font-size:18px;font-weight:bold;letter-spacing:2px;");
    topBar->addWidget(titleLbl);
    topBar->addStretch();

    auto makeLabel = [](const QString& text){
        QLabel* l = new QLabel(text);
        l->setStyleSheet("color:#8899bb;font-size:11px;font-family:monospace;");
        return l;
    };

    m_nodesSpin = new QSpinBox;
    m_nodesSpin->setRange(3,14); m_nodesSpin->setValue(7);
    m_nodesSpin->setStyleSheet(SPIN_CSS); m_nodesSpin->setFixedWidth(55);

    m_genSpin = new QSpinBox;
    m_genSpin->setRange(10,100); m_genSpin->setValue(50);
    m_genSpin->setStyleSheet(SPIN_CSS); m_genSpin->setFixedWidth(55);

    m_diffSlider   = new QSlider(Qt::Horizontal); m_diffSlider->setRange(0,100);   m_diffSlider->setValue(50);
    m_rewardSlider = new QSlider(Qt::Horizontal); m_rewardSlider->setRange(0,100); m_rewardSlider->setValue(50);
    m_envSlider    = new QSlider(Qt::Horizontal); m_envSlider->setRange(0,100);    m_envSlider->setValue(50);
    m_densSlider   = new QSlider(Qt::Horizontal); m_densSlider->setRange(0,100);   m_densSlider->setValue(30);

    for (auto* sl : {m_diffSlider,m_rewardSlider,m_envSlider,m_densSlider}) {
        sl->setFixedWidth(75); sl->setStyleSheet(SLIDER_CSS);
    }

    topBar->addWidget(makeLabel("Nodes")); topBar->addWidget(m_nodesSpin);
    topBar->addSpacing(6);
    topBar->addWidget(makeLabel("Gens")); topBar->addWidget(m_genSpin);
    topBar->addSpacing(6);
    topBar->addWidget(makeLabel("Diff"));   topBar->addWidget(m_diffSlider);
    topBar->addWidget(makeLabel("Reward")); topBar->addWidget(m_rewardSlider);
    topBar->addWidget(makeLabel("Env"));    topBar->addWidget(m_envSlider);
    topBar->addWidget(makeLabel("Density")); topBar->addWidget(m_densSlider);
    topBar->addSpacing(10);

    QPushButton* genBtn = new QPushButton("GENERATE");
    genBtn->setStyleSheet(BTN_CSS);
    genBtn->setFixedHeight(36);
    genBtn->setCursor(Qt::PointingHandCursor);
    topBar->addWidget(genBtn);
    connect(genBtn, &QPushButton::clicked, this, &WfcExplorer::regenerate);

    mainLay->addLayout(topBar);

    QFrame* sep = new QFrame;
    sep->setFrameShape(QFrame::HLine);
    sep->setStyleSheet("color:rgba(40,60,120,140);");
    mainLay->addWidget(sep);

    // ── Content ────────────────────────────────────────────────────────────────
    QHBoxLayout* contentLay = new QHBoxLayout;
    contentLay->setSpacing(10);

    // Network graph
    m_scene    = new QGraphicsScene(this);
    m_graphView = new NetworkGraphView(m_scene, this);
    m_graphView->setRenderHint(QPainter::Antialiasing);
    m_graphView->setDragMode(QGraphicsView::ScrollHandDrag);
    m_graphView->setStyleSheet(
        "QGraphicsView{background:rgba(4,8,24,255);border:1px solid rgba(40,60,120,160);"
        "border-radius:8px;}");
    m_graphView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_graphView->onNodeClicked = [this](int id) {
        m_selectedNode = nullptr;
        for (auto& n : m_network.nodes)
            if (n.id==id) { m_selectedNode=&n; break; }
        buildGraph();
        showSystem(id);
    };
    contentLay->addWidget(m_graphView, 3);

    // Right side panel
    QWidget* sideW = new QWidget; sideW->setFixedWidth(360);
    QVBoxLayout* sideLay = new QVBoxLayout(sideW);
    sideLay->setContentsMargins(0,0,0,0);
    sideLay->setSpacing(6);

    // WFC/GA metrics panel
    m_gaMetricsLabel = new QLabel("WFC + GA metrics will appear here after generation.");
    m_gaMetricsLabel->setStyleSheet(METRICS_CSS);
    m_gaMetricsLabel->setWordWrap(true);
    m_gaMetricsLabel->setFixedHeight(72);
    sideLay->addWidget(m_gaMetricsLabel);

    // Node info
    m_nodeInfoLabel = new QLabel("Click a node to inspect its system.");
    m_nodeInfoLabel->setStyleSheet(INFO_CSS);
    m_nodeInfoLabel->setWordWrap(true);
    m_nodeInfoLabel->setFixedHeight(110);
    sideLay->addWidget(m_nodeInfoLabel);

    QLabel* treeTitleLbl = new QLabel("FILE SYSTEM");
    treeTitleLbl->setStyleSheet("color:#556688;font-size:11px;font-family:monospace;letter-spacing:2px;");
    sideLay->addWidget(treeTitleLbl);

    m_fileTree = new QTreeWidget;
    m_fileTree->setHeaderHidden(true);
    m_fileTree->setStyleSheet(TREE_CSS);
    m_fileTree->setIndentation(14);
    sideLay->addWidget(m_fileTree, 1);

    contentLay->addWidget(sideW, 0);
    mainLay->addLayout(contentLay, 1);

    // ── Status bar ─────────────────────────────────────────────────────────────
    m_statusLabel = new QLabel;
    m_statusLabel->setStyleSheet(STATUS_CSS);
    mainLay->addWidget(m_statusLabel);

    regenerate();
}

// ── Regenerate ────────────────────────────────────────────────────────────────

void WfcExplorer::regenerate() {
    m_params.nodeCount         = m_nodesSpin->value();
    m_params.gaGenerations     = m_genSpin->value();
    m_params.gaPopulation      = 50;
    m_params.targetDifficulty  = m_diffSlider->value()   / 100.f;
    m_params.targetReward      = m_rewardSlider->value() / 100.f;
    m_params.targetEnvironment = m_envSlider->value()    / 100.f;
    m_params.connectionDensity = m_densSlider->value()   / 100.f;
    m_params.seed              = 0;

    WfcGenerator gen;
    m_network      = gen.generate(m_params);
    m_selectedNode = nullptr;
    m_fileTree->clear();
    m_nodeInfoLabel->setText("Click a node to inspect its system.");

    // Update GA metrics panel
    m_gaMetricsLabel->setText(
        QString("<b style='color:#8899ff;'>WFC→GA  |  Gens: %1  |  Fitness: %2</b><br>"
                "<span style='color:#e03040;'>Diff: %3</span>  "
                "<span style='color:#00d0e8;'>Expl: %4</span>  "
                "<span style='color:#88ee44;'>Prog: %5</span>  "
                "<span style='color:#aaaaaa;'>Nodes: %6  |  Edges: %7</span>")
        .arg(m_network.gaGenerations)
        .arg(m_network.gaConvergence, 0, 'f', 3)
        .arg(m_network.diffScore,  0, 'f', 3)
        .arg(m_network.explScore,  0, 'f', 3)
        .arg(m_network.progScore,  0, 'f', 3)
        .arg((int)m_network.nodes.size())
        .arg((int)m_network.edges.size())
    );

    buildGraph();
    updateStatus();

    if (!m_network.nodes.empty()) {
        m_selectedNode = &m_network.nodes[0];
        buildGraph();
        showSystem(m_network.nodes[0].id);
    }
}

// ── Graph drawing ─────────────────────────────────────────────────────────────

void WfcExplorer::buildGraph() {
    m_scene->clear();

    // Edges
    for (auto& edge : m_network.edges) {
        NetworkNode *from=nullptr, *to=nullptr;
        for (auto& n : m_network.nodes) {
            if (n.id==edge.fromId) from=&n;
            if (n.id==edge.toId)   to  =&n;
        }
        if (!from||!to) continue;
        QColor col;
        switch(edge.connType) {
        case ConnType::ETHERNET: col=QColor(140,100,0);  break;
        case ConnType::WIFI:     col=QColor(30,100,200); break;
        case ConnType::FIBER:    col=QColor(180,180,200);break;
        }
        auto* line = m_scene->addLine(
            from->position.x(), from->position.y(),
            to->position.x(),   to->position.y(),
            QPen(col, 2.f));
        line->setData(0,-1); line->setZValue(0);
    }

    // Nodes
    for (auto& node : m_network.nodes) {
        bool sel = (m_selectedNode && m_selectedNode->id==node.id);
        QColor fill = nodeColor(node.type);
        QPen pen;
        if      (sel)                               pen=QPen(QColor(0xFF,0xD7,0x00),3.5f);
        else if (node.type==NodeType::ENTRY_POINT)  pen=QPen(QColor(0x22,0xCC,0x44),3.0f);
        else                                        pen=QPen(QColor(0x55,0x77,0xAA),2.0f);

        auto* el = m_scene->addEllipse(
            node.position.x()-34, node.position.y()-34, 68, 68,
            pen, QBrush(fill));
        el->setData(0, node.id);
        el->setCursor(Qt::PointingHandCursor);
        el->setZValue(1);

        auto* inner = m_scene->addText(
            QString::fromStdString(node.name.substr(0,5)),
            QFont("Monospace",7,QFont::Bold));
        inner->setDefaultTextColor(QColor(220,230,255));
        inner->setData(0,-1);
        inner->setPos(node.position.x()-inner->boundingRect().width()/2.0,
                      node.position.y()-inner->boundingRect().height()/2.0);
        inner->setZValue(2);

        auto* lbl = m_scene->addText(
            QString::fromStdString(node.name), QFont("Monospace",7));
        lbl->setDefaultTextColor(QColor(160,175,210));
        lbl->setData(0,-1);
        lbl->setPos(node.position.x()-lbl->boundingRect().width()/2.0,
                    node.position.y()+36);
        lbl->setZValue(2);
    }

    QTimer::singleShot(0, this, [this]{ fitGraph(); });
}

void WfcExplorer::fitGraph() {
    QRectF b = m_scene->itemsBoundingRect();
    if (!b.isEmpty()) m_graphView->fitInView(b.adjusted(-60,-60,60,60), Qt::KeepAspectRatio);
}

void WfcExplorer::showEvent(QShowEvent* e) {
    QWidget::showEvent(e);
    QTimer::singleShot(0, this, [this]{ fitGraph(); });
}

// ── File tree ─────────────────────────────────────────────────────────────────

void WfcExplorer::populateTree(QTreeWidgetItem* parent, const FileNode& node) {
    std::vector<const FileNode*> folders, files;
    for (auto& ch : node.children)
        (ch.type==FileType::FOLDER ? folders : files).push_back(&ch);

    auto addItem = [&](const FileNode& ch) {
        QString display;
        if (ch.type==FileType::FOLDER)
            display = QString::fromStdString(ch.name);
        else
            display = filePrefix(ch.type,ch.isSensitive) + " " + QString::fromStdString(ch.name);

        QTreeWidgetItem* item = new QTreeWidgetItem;
        item->setText(0, display);
        item->setForeground(0, QBrush(fileColor(ch.type, ch.isSensitive)));

        bool bold = ch.type==FileType::CORE || ch.type==FileType::ANTIVIRUS
                 || ch.type==FileType::SUPER_ANTIVIRUS
                 || ch.type==FileType::SUPERVISOR || ch.isSensitive;
        if (bold) { QFont f=item->font(0); f.setBold(true); item->setFont(0,f); }

        if (parent) parent->addChild(item);
        else        m_fileTree->addTopLevelItem(item);

        if (ch.type==FileType::FOLDER) populateTree(item, ch);
    };

    for (auto* f : folders) addItem(*f);
    for (auto* f : files)   addItem(*f);
}

void WfcExplorer::showSystem(int nodeId) {
    m_fileTree->clear();
    auto it = m_network.systems.find(nodeId);
    if (it==m_network.systems.end()) return;

    const SystemData& sys = it->second;
    NetworkNode* node = nullptr;
    for (auto& n : m_network.nodes) if(n.id==nodeId){node=&n;break;}
    if (!node) return;

    QString os = (sys.os==OsType::WINDOWS)?"Windows":"Linux";
    QString variant;
    if (sys.bossVariant)    variant=" [Boss]";
    if (sys.faxVariant)     variant=" [Fax]";
    if (sys.consoleVariant) variant=" [Console]";

    m_nodeInfoLabel->setText(
        QString("<b style='color:#ddddff;'>%1</b>"
                "<br><span style='color:#8899cc;'>%2%3 · %4</span>"
                "<br>"
                "<span style='color:#00d0e8;'>Cores:%5</span> "
                "<span style='color:#e03040;'>AV:%6</span> "
                "<span style='color:#ff0050;'>SAV:%7</span> "
                "<span style='color:#cc44ee;'>SV:%8</span>"
                "<br>"
                "<span style='color:#ffcc00;'>Archives:%9</span> "
                "<span style='color:#ff6496;'>Sensitive:%10</span> "
                "<span style='color:#8888aa;'>Passive:%11</span>")
        .arg(QString::fromStdString(node->name))
        .arg(nodeTypeName(node->type))
        .arg(variant).arg(os)
        .arg(sys.coreCount)
        .arg(sys.avCount)
        .arg(sys.savCount)
        .arg(sys.supervisorCount)
        .arg(sys.archiveCount)
        .arg(sys.sensitiveCount)
        .arg(sys.passiveCount)
    );

    populateTree(nullptr, sys.root);
    m_fileTree->expandToDepth(1);
}

// ── Status bar ────────────────────────────────────────────────────────────────

void WfcExplorer::updateStatus() {
    // Count system type distribution
    std::map<NodeType,int> typeCnt;
    for (auto& n : m_network.nodes) typeCnt[n.type]++;

    m_statusLabel->setText(
        QString("Nodes:%1 Edges:%2 | "
                "Entry:%3 PC:%4 SRV:%5 FW:%6 PRN:%7 CON:%8 | "
                "Diff:%9 Reward:%10 Env:%11 Density:%12")
        .arg((int)m_network.nodes.size())
        .arg((int)m_network.edges.size())
        .arg(typeCnt[NodeType::ENTRY_POINT])
        .arg(typeCnt[NodeType::COMPUTER])
        .arg(typeCnt[NodeType::SERVER])
        .arg(typeCnt[NodeType::FIREWALL])
        .arg(typeCnt[NodeType::PRINTER])
        .arg(typeCnt[NodeType::CONSOLE])
        .arg(m_params.targetDifficulty,  0,'f',2)
        .arg(m_params.targetReward,      0,'f',2)
        .arg(m_params.targetEnvironment, 0,'f',2)
        .arg(m_params.connectionDensity, 0,'f',2)
    );
}

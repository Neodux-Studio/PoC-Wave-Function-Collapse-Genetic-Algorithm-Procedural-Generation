#pragma once
#include <string>
#include <vector>
#include <map>
#include <QPointF>

enum class NodeType { ENTRY_POINT, COMPUTER, SERVER, FIREWALL, PRINTER, CONSOLE };
enum class OsType   { WINDOWS, LINUX };
enum class ConnType { ETHERNET, WIFI, FIBER };
enum class FileType {
    FOLDER, GENERIC, TEXT, EMAIL, PICTURE, MUSIC, VIDEO,
    CORE, ANTIVIRUS, SUPER_ANTIVIRUS, SUPERVISOR, ARCHIVE, LOG
};

struct FileNode {
    std::string name;
    FileType    type        = FileType::GENERIC;
    bool        isSensitive = false;
    int         grade       = 1;
    std::string avSub;
    std::vector<FileNode> children;
};

struct NetworkEdge {
    int      fromId, toId;
    ConnType connType;
};

struct NetworkNode {
    int         id;
    NodeType    type;
    std::string name;
    QPointF     position;
};

struct SystemData {
    OsType os;
    bool   bossVariant  = false;
    bool   faxVariant   = false;
    bool   consoleVariant = false;
    FileNode root;
    int coreCount       = 0;
    int sensitiveCount  = 0;
    int avCount         = 0;
    int savCount        = 0;
    int supervisorCount = 0;
    int archiveCount    = 0;
    int passiveCount    = 0;
};

struct NetworkData {
    std::vector<NetworkNode>    nodes;
    std::vector<NetworkEdge>    edges;
    std::map<int, SystemData>   systems;
    // WFC/GA telemetry shown in the UI
    float fitnessScore  = 0.f;
    float diffScore     = 0.f;
    float explScore     = 0.f;
    float progScore     = 0.f;
    int   gaGenerations = 0;
    float gaConvergence = 0.f;
};

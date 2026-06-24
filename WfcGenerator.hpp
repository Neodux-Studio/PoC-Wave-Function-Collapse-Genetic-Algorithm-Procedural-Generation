#pragma once
#include "WfcData.hpp"
#include <random>
#include <vector>
#include <set>

enum class FolderZone { SYSTEM, USER, DATA, LOGS, PROGRAMS, TEMP };

struct WfcParams {
    int   nodeCount         = 7;
    float connectionDensity = 0.3f;
    float targetDifficulty  = 0.5f;
    float targetReward      = 0.5f;
    float targetEnvironment = 0.5f;
    int   gaPopulation      = 50;
    int   gaGenerations     = 50;
    unsigned int seed       = 0;
};

class WfcGenerator {
public:
    NetworkData generate(const WfcParams& p);

private:
    // ── WFC: network type assignment ──────────────────────────────
    using TypeDomain = std::vector<NodeType>;

    static bool adjacentCompatible(NodeType a, NodeType b);
    static float typeWeight(NodeType t);

    void buildSpanningTree(NetworkData& net, int N);
    void addExtraEdges(NetworkData& net, int N, float density);
    void layoutNodes(NetworkData& net);

    std::vector<NodeType> wfcAssignTypes(const NetworkData& net,
                                         const std::vector<int>& genes);
    void wfcPropagate(std::vector<TypeDomain>& domains,
                      const std::vector<std::vector<int>>& adj,
                      int changed);

    // ── WFC: system file placement ────────────────────────────────
    static FolderZone          detectZone(const std::string& path, OsType os);
    static std::vector<FileType> zoneAllowedTypes(FolderZone z, NodeType sysType);

    SystemData buildSystem(NodeType nodeType, const WfcParams& p,
                           float diff, float reward, float env);
    FileNode   buildWindowsSkeleton(const std::string& user);
    FileNode   buildLinuxSkeleton(const std::string& user);
    FileNode   buildConsoleSkeleton();
    void       wfcPlaceFiles(FileNode& root, NodeType sysType, OsType os,
                             const std::string& user, SystemData& sys,
                             float diff, float reward, float env, int& idCtr);
    void       collectFolderPaths(const FileNode& node, const std::string& path,
                                  std::vector<std::string>& out);
    FileNode*  findFolder(FileNode& root, const std::string& path);

    // ── GA ────────────────────────────────────────────────────────
    struct Chromosome {
        std::vector<int> genes;   // genes[i] = type index for node i+1
        float fitness = 0.f;
        float fDiff   = 0.f;
        float fExpl   = 0.f;
        float fProg   = 0.f;
    };

    Chromosome randomChromosome(const NetworkData& net, int maxType);
    void       repairWithWfc(Chromosome& c, const NetworkData& net);
    float      evalFitness(Chromosome& c, const NetworkData& net,
                           const WfcParams& p);
    float      calcDiffScore(const Chromosome& c, const NetworkData& net);
    float      calcExplScore(const Chromosome& c, const NetworkData& net);
    float      calcProgScore(const Chromosome& c, const NetworkData& net);

    Chromosome gaSelect(const std::vector<Chromosome>& pop, int tournSize);
    Chromosome gaCrossover(const Chromosome& a, const Chromosome& b, float prob);
    void       gaMutate(Chromosome& c, float rate, int maxType);
    Chromosome gaEvolve(const NetworkData& net, const WfcParams& p,
                        int& outGenerations, float& outConvergence);

    // ── Helpers ───────────────────────────────────────────────────
    std::string makeFileName(FileType type, const std::string& avSub,
                             int grade, int id);
    std::string rndWord();
    ConnType    rndConn();
    NodeType    indexToNodeType(int i);
    int         nodeTypeToIndex(NodeType t);

    int   rndInt (int lo, int hi);
    bool  rndBool(float prob);
    float rndFloat(float lo, float hi);

    std::mt19937 m_rng;

    static const std::vector<std::string> s_words;
    static const std::vector<std::string> s_avTypes;
    static const std::vector<std::string> s_savTypes;
    static const std::vector<std::string> s_emailTopics;
    static const std::vector<std::string> s_usernames;
    static const std::vector<std::string> s_serverPurpose;
};

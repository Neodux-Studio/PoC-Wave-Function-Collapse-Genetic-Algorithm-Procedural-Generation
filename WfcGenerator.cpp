#include "WfcGenerator.hpp"
#include <algorithm>
#include <cmath>
#include <chrono>
#include <map>
#include <numeric>
#include <queue>
#include <set>
#include <sstream>

struct FolderSlot {
    std::string              path;
    FolderZone               zone;
    std::map<FileType,float> domain;
};

// ── Static pools ──────────────────────────────────────────────────────────────

const std::vector<std::string> WfcGenerator::s_words = {
    "alpha","beta","cache","data","exec","flux","ghost","hash","index","journal",
    "kernel","loop","matrix","node","orbit","proxy","queue","relay","signal","token",
    "update","vector","watch","xenon","yield","zero","archive","backup","config","delta",
    "engine","filter","gamma","host","image","link","module","nexus","output","patch",
    "query","report","shell","trace","unity","valid","worker","xray","loader","cipher",
    "daemon","fragment","guard","handler","invoke","logger","macro","packet","router","sector"
};

const std::vector<std::string> WfcGenerator::s_avTypes = {
    "sentry","blocker","magnet","locker","trap","paladin","regulator","savior",
    "shield","tunnel","angel","urgency","manager","controller","smoke","drill",
    "hunter","jurist","inquisitor","general"
};

const std::vector<std::string> WfcGenerator::s_savTypes = {
    "BLACKHOLE","TOXIC","LEGION","CENTURION","METEOR","HYDRA"
};

const std::vector<std::string> WfcGenerator::s_emailTopics = {
    "meeting","invoice","report","update","alert","notice","request",
    "proposal","contract","schedule","reminder","info","review","order"
};

const std::vector<std::string> WfcGenerator::s_usernames = {
    "alice","bob","charlie","david","emma","frank","grace","henry","iris","jack"
};

const std::vector<std::string> WfcGenerator::s_serverPurpose = {
    "DB","WEB","MAIL","FILES","BACKUP","APP","PROXY","AUTH","LOG","API"
};

// ── Helpers ───────────────────────────────────────────────────────────────────

int   WfcGenerator::rndInt (int lo, int hi)        { return std::uniform_int_distribution<int>(lo,hi)(m_rng); }
bool  WfcGenerator::rndBool(float p)               { return std::uniform_real_distribution<float>(0,1)(m_rng) < p; }
float WfcGenerator::rndFloat(float lo, float hi)   { return std::uniform_real_distribution<float>(lo,hi)(m_rng); }

ConnType WfcGenerator::rndConn() {
    int r = rndInt(0,99);
    if (r < 60) return ConnType::ETHERNET;
    if (r < 85) return ConnType::WIFI;
    return ConnType::FIBER;
}

NodeType WfcGenerator::indexToNodeType(int i) {
    switch(i) {
    case 0: return NodeType::COMPUTER;
    case 1: return NodeType::SERVER;
    case 2: return NodeType::FIREWALL;
    case 3: return NodeType::PRINTER;
    case 4: return NodeType::CONSOLE;
    default: return NodeType::COMPUTER;
    }
}

int WfcGenerator::nodeTypeToIndex(NodeType t) {
    switch(t) {
    case NodeType::COMPUTER:    return 0;
    case NodeType::SERVER:      return 1;
    case NodeType::FIREWALL:    return 2;
    case NodeType::PRINTER:     return 3;
    case NodeType::CONSOLE:     return 4;
    default:                    return 0;
    }
}

std::string WfcGenerator::rndWord() {
    return s_words[rndInt(0, (int)s_words.size()-1)];
}

std::string WfcGenerator::makeFileName(FileType type, const std::string& avSub,
                                        int grade, int id) {
    auto twoDigit = [](int n) { return (n<10?"0":"")+std::to_string(n); };
    std::string date = twoDigit(rndInt(1,28)) + twoDigit(rndInt(1,12)) + "2025";
    switch(type) {
    case FileType::CORE:          return "CORE_" + twoDigit(id) + ".sys";
    case FileType::ANTIVIRUS:     return avSub + "_" + std::to_string(grade) + "_" + twoDigit(id) + ".av";
    case FileType::SUPER_ANTIVIRUS: return avSub + "_" + std::to_string(grade) + "_" + twoDigit(id) + ".sav";
    case FileType::SUPERVISOR:    return "supervisor_" + twoDigit(id) + ".sv";
    case FileType::ARCHIVE:       return rndWord() + ".zip";
    case FileType::TEXT:          return rndWord() + (rndBool(0.4f)?"_"+rndWord():"") + ".txt";
    case FileType::EMAIL:         return s_emailTopics[rndInt(0,(int)s_emailTopics.size()-1)] + "_" + date + ".eml";
    case FileType::PICTURE:       return rndWord() + ".png";
    case FileType::MUSIC:         return rndWord() + ".mp3";
    case FileType::VIDEO:         return rndWord() + ".mp4";
    case FileType::LOG:           return date + ".log";
    default:                      return rndWord() + (rndBool(0.35f)?rndWord():"");
    }
}

// ── WFC: adjacency compatibility ──────────────────────────────────────────────
// Defines which system types may be directly connected in the network.

bool WfcGenerator::adjacentCompatible(NodeType a, NodeType b) {
    // Symmetric: check both ways
    auto check = [](NodeType x, NodeType y) -> bool {
        switch(x) {
        case NodeType::ENTRY_POINT:
            // Entry connects to everything except PRINTER directly
            return y != NodeType::PRINTER;
        case NodeType::FIREWALL:
            // Firewall gates COMPUTER and SERVER only; no chains, no printers/consoles
            return y == NodeType::COMPUTER || y == NodeType::SERVER || y == NodeType::ENTRY_POINT;
        case NodeType::PRINTER:
            // Printer only connects to computers
            return y == NodeType::COMPUTER;
        case NodeType::CONSOLE:
            // Console connects to computers and servers (rare device)
            return y == NodeType::COMPUTER || y == NodeType::SERVER;
        default:
            return true;
        }
    };
    return check(a, b) && check(b, a);
}

float WfcGenerator::typeWeight(NodeType t) {
    switch(t) {
    case NodeType::COMPUTER:    return 1.0f;
    case NodeType::SERVER:      return 2.0f;
    case NodeType::FIREWALL:    return 4.0f;
    case NodeType::PRINTER:     return 0.5f;
    case NodeType::CONSOLE:     return 3.0f;
    default:                    return 0.0f;
    }
}

// ── Topology ──────────────────────────────────────────────────────────────────

void WfcGenerator::buildSpanningTree(NetworkData& net, int N) {
    // Prüfer-like random spanning tree: attach each new node to a random existing one
    for (int i = 1; i < N; ++i) {
        NetworkEdge e;
        e.fromId   = rndInt(0, i-1);
        e.toId     = i;
        e.connType = rndConn();
        net.edges.push_back(e);
    }
}

void WfcGenerator::addExtraEdges(NetworkData& net, int N, float density) {
    int extra = (int)(N * density * 1.5f);
    for (int k = 0; k < extra * 3 && extra > 0; ++k) {
        int a = rndInt(0, N-1), b = rndInt(0, N-1);
        if (a == b) continue;
        bool dup = false;
        for (auto& e : net.edges)
            if ((e.fromId==a&&e.toId==b)||(e.fromId==b&&e.toId==a)) { dup=true; break; }
        if (!dup) {
            net.edges.push_back({a, b, rndConn()});
            --extra;
        }
    }
}

void WfcGenerator::layoutNodes(NetworkData& net) {
    const int N = (int)net.nodes.size();
    std::vector<int> layer(N, -1);
    std::vector<std::vector<int>> adj(N);
    for (auto& e : net.edges) {
        adj[e.fromId].push_back(e.toId);
        adj[e.toId].push_back(e.fromId);
    }

    std::vector<int> queue = {0};
    layer[0] = 0;
    for (int qi = 0; qi < (int)queue.size(); ++qi) {
        int cur = queue[qi];
        for (int nb : adj[cur])
            if (layer[nb]==-1) { layer[nb]=layer[cur]+1; queue.push_back(nb); }
    }

    int maxLayer = *std::max_element(layer.begin(), layer.end());
    std::vector<std::vector<int>> layerNodes(maxLayer+1);
    for (int i = 0; i < N; ++i) layerNodes[layer[i]].push_back(i);

    const float cx=400, cy=300, R=140, PI=3.14159265f;
    for (int li = 0; li <= maxLayer; ++li) {
        auto& g = layerNodes[li];
        float r = li * R;
        for (int k = 0; k < (int)g.size(); ++k) {
            int id = g[k];
            if (li==0) { net.nodes[id].position={cx,cy}; continue; }
            float a = (2.f*PI*k)/(float)g.size();
            net.nodes[id].position = {
                cx + r*std::cos(a) + (float)rndInt(-15,15),
                cy + r*std::sin(a) + (float)rndInt(-15,15)
            };
        }
    }
}

// ── WFC: network type propagation ─────────────────────────────────────────────

void WfcGenerator::wfcPropagate(std::vector<TypeDomain>& domains,
                                  const std::vector<std::vector<int>>& adj,
                                  int changed) {
    std::queue<int> q;
    std::set<int>   inQ;
    q.push(changed); inQ.insert(changed);

    while (!q.empty()) {
        int cur = q.front(); q.pop(); inQ.erase(cur);
        for (int nb : adj[cur]) {
            TypeDomain next;
            for (NodeType t : domains[nb]) {
                bool ok = false;
                for (NodeType ct : domains[cur])
                    if (adjacentCompatible(ct, t)) { ok=true; break; }
                if (ok) next.push_back(t);
            }
            if (next.size() < domains[nb].size()) {
                if (next.empty()) next.push_back(NodeType::COMPUTER);
                domains[nb] = next;
                if (!inQ.count(nb)) { q.push(nb); inQ.insert(nb); }
            }
        }
    }
}

std::vector<NodeType> WfcGenerator::wfcAssignTypes(const NetworkData& net,
                                                     const std::vector<int>& genes) {
    const int N = (int)net.nodes.size();
    std::vector<std::vector<int>> adj(N);
    for (auto& e : net.edges) {
        adj[e.fromId].push_back(e.toId);
        adj[e.toId].push_back(e.fromId);
    }

    // Initialise domains
    std::vector<TypeDomain> domains(N);
    domains[0] = {NodeType::ENTRY_POINT};
    for (int i = 1; i < N; ++i) {
        if (!genes.empty() && i-1 < (int)genes.size()) {
            // Use chromosome hint as starting domain (single type, may be repaired)
            domains[i] = {indexToNodeType(genes[i-1])};
        } else {
            domains[i] = {NodeType::COMPUTER, NodeType::SERVER,
                          NodeType::FIREWALL, NodeType::PRINTER, NodeType::CONSOLE};
        }
    }

    // Propagate from entry
    wfcPropagate(domains, adj, 0);

    // Collapse any remaining multi-type nodes (pure WFC collapse, random weighted)
    std::vector<bool> collapsed(N, false);
    collapsed[0] = true;
    for (int i = 1; i < N; ++i) collapsed[i] = (domains[i].size() == 1);

    for (int round = 0; round < N; ++round) {
        int pick = -1, minE = 999;
        for (int i = 1; i < N; ++i)
            if (!collapsed[i] && (int)domains[i].size() < minE)
                { minE=(int)domains[i].size(); pick=i; }
        if (pick == -1) break;
        if (domains[pick].empty()) domains[pick]={NodeType::COMPUTER};
        NodeType chosen = domains[pick][rndInt(0,(int)domains[pick].size()-1)];
        domains[pick] = {chosen};
        collapsed[pick] = true;
        wfcPropagate(domains, adj, pick);
    }

    std::vector<NodeType> result(N);
    for (int i = 0; i < N; ++i)
        result[i] = domains[i].empty() ? NodeType::COMPUTER : domains[i][0];
    return result;
}

// ── GA ────────────────────────────────────────────────────────────────────────

WfcGenerator::Chromosome WfcGenerator::randomChromosome(const NetworkData& net, int maxType) {
    Chromosome c;
    int N = (int)net.nodes.size();
    c.genes.resize(N-1);
    for (auto& g : c.genes) g = rndInt(0, maxType);
    return c;
}

void WfcGenerator::repairWithWfc(Chromosome& c, const NetworkData& net) {
    // Run WFC with chromosome as hint; update genes to match WFC result
    auto types = wfcAssignTypes(net, c.genes);
    for (int i = 1; i < (int)types.size(); ++i)
        if (i-1 < (int)c.genes.size())
            c.genes[i-1] = nodeTypeToIndex(types[i]);
}

float WfcGenerator::calcDiffScore(const Chromosome& c, const NetworkData& net) {
    (void)net;
    static const float w[] = {1.f, 2.f, 4.f, 0.5f, 3.f};
    float sum = 0.f;
    for (int g : c.genes) sum += w[std::clamp(g,0,4)];
    float maxVal = 4.f * (float)c.genes.size();
    return maxVal > 0.f ? std::min(1.f, sum / maxVal) : 0.f;
}

float WfcGenerator::calcExplScore(const Chromosome& c, const NetworkData& net) {
    int N = (int)net.nodes.size();
    std::vector<std::vector<int>> adj(N);
    for (auto& e : net.edges) {
        adj[e.fromId].push_back(e.toId);
        adj[e.toId].push_back(e.fromId);
    }
    // BFS diameter from entry
    std::vector<int> dist(N,-1);
    dist[0]=0;
    std::queue<int> q; q.push(0);
    int maxDist=0;
    while(!q.empty()){
        int cur=q.front();q.pop();
        for(int nb:adj[cur]) if(dist[nb]==-1){ dist[nb]=dist[cur]+1; maxDist=std::max(maxDist,dist[nb]); q.push(nb);}
    }
    float depthScore  = (float)maxDist / (float)std::max(1,N-1);
    int treeE = N-1, totalE = (int)net.edges.size();
    float edgeScore = std::min(1.f, (float)(totalE-treeE) / (float)std::max(1,N));
    // Reward variety of node types
    std::set<int> uniqueTypes(c.genes.begin(), c.genes.end());
    float varietyScore = (float)uniqueTypes.size() / 5.f;
    return 0.4f*depthScore + 0.3f*edgeScore + 0.3f*varietyScore;
}

float WfcGenerator::calcProgScore(const Chromosome& c, const NetworkData& net) {
    int N = (int)net.nodes.size();
    std::vector<std::vector<int>> adj(N);
    for (auto& e : net.edges) {
        adj[e.fromId].push_back(e.toId);
        adj[e.toId].push_back(e.fromId);
    }
    // BFS depths from entry
    std::vector<int> depth(N,-1);
    depth[0]=0;
    std::queue<int> q; q.push(0);
    while(!q.empty()){int cur=q.front();q.pop();for(int nb:adj[cur])if(depth[nb]==-1){depth[nb]=depth[cur]+1;q.push(nb);}}

    // Good progression: firewalls appear at intermediate depths (gate deeper content)
    std::map<int,int> typeCounts;
    for (int g:c.genes) typeCounts[g]++;
    float diversityScore = std::min(1.f,(float)typeCounts.size()/3.f);

    // Firewalls positioned to gate high-value nodes (servers, consoles)
    int firewalls=0, firewallsGating=0;
    for (int i=1;i<N;++i){
        int t = (i-1<(int)c.genes.size())? c.genes[i-1]:0;
        if(t==2){// FIREWALL
            firewalls++;
            // check if any neighbor is deeper server/console
            for(int nb:adj[i]){
                int nbt=(nb==0)?-1:(nb-1<(int)c.genes.size()?c.genes[nb-1]:0);
                if((nbt==1||nbt==4)&&depth[nb]>depth[i]){firewallsGating++;break;}
            }
        }
    }
    float gatScore = firewalls>0 ? (float)firewallsGating/firewalls : 0.2f;
    // No firewalls at all = poor progression
    if(firewalls==0) gatScore=0.1f;
    return 0.5f*diversityScore + 0.5f*gatScore;
}

float WfcGenerator::evalFitness(Chromosome& c, const NetworkData& net,
                                  const WfcParams& p) {
    (void)p;
    c.fDiff = calcDiffScore(c, net);
    c.fExpl = calcExplScore(c, net);
    c.fProg = calcProgScore(c, net);
    c.fitness = 0.4f*c.fDiff + 0.3f*c.fExpl + 0.3f*c.fProg;
    return c.fitness;
}

WfcGenerator::Chromosome WfcGenerator::gaSelect(const std::vector<Chromosome>& pop,
                                                   int tournSize) {
    int best = rndInt(0,(int)pop.size()-1);
    for (int t=1;t<tournSize;++t){
        int cand = rndInt(0,(int)pop.size()-1);
        if(pop[cand].fitness > pop[best].fitness) best=cand;
    }
    return pop[best];
}

WfcGenerator::Chromosome WfcGenerator::gaCrossover(const Chromosome& a,
                                                     const Chromosome& b,
                                                     float prob) {
    if (!rndBool(prob) || a.genes.size()<2) return a;
    Chromosome child = a;
    int L=(int)a.genes.size();
    int p1=rndInt(0,L-2), p2=rndInt(p1+1,L-1);
    for(int i=p1;i<=p2;++i) child.genes[i]=b.genes[std::min(i,(int)b.genes.size()-1)];
    return child;
}

void WfcGenerator::gaMutate(Chromosome& c, float rate, int maxType) {
    for (auto& g : c.genes)
        if (rndBool(rate)) g = rndInt(0, maxType);
}

WfcGenerator::Chromosome WfcGenerator::gaEvolve(const NetworkData& net,
                                                   const WfcParams& p,
                                                   int& outGenerations,
                                                   float& outConvergence) {
    constexpr int maxType = 4; // 0..4 = COMPUTER..CONSOLE
    int popSize = std::max(10, p.gaPopulation);
    int maxGen  = std::max(10, p.gaGenerations);

    // Initial population: WFC-generated random chromosomes
    std::vector<Chromosome> pop;
    pop.reserve(popSize);
    for (int i=0;i<popSize;++i){
        Chromosome c = randomChromosome(net, maxType);
        repairWithWfc(c, net);
        evalFitness(c, net, p);
        pop.push_back(c);
    }

    float prevBest = 0.f;
    int stallCount = 0;
    outGenerations = 0;

    for (int gen=0;gen<maxGen;++gen){
        std::sort(pop.begin(),pop.end(),[](auto&a,auto&b){return a.fitness>b.fitness;});
        float best = pop[0].fitness;
        outGenerations = gen+1;

        // Check convergence (stall for 8 generations)
        if (std::abs(best-prevBest)<1e-4f) {
            if (++stallCount >= 8) break;
        } else {
            stallCount=0; prevBest=best;
        }

        // New generation
        std::vector<Chromosome> next;
        next.reserve(popSize);
        // Elitism: top 2
        next.push_back(pop[0]);
        next.push_back(pop[1]);

        while ((int)next.size()<popSize) {
            Chromosome parent1 = gaSelect(pop, 3);
            Chromosome parent2 = gaSelect(pop, 3);
            Chromosome child   = gaCrossover(parent1, parent2, 0.8f);
            gaMutate(child, 0.01f, maxType);
            repairWithWfc(child, net);
            evalFitness(child, net, p);
            next.push_back(std::move(child));
        }
        pop = std::move(next);
    }

    std::sort(pop.begin(),pop.end(),[](auto&a,auto&b){return a.fitness>b.fitness;});
    outConvergence = pop[0].fitness;
    return pop[0];
}

// ── WFC: system file zones ─────────────────────────────────────────────────────

FolderZone WfcGenerator::detectZone(const std::string& path, OsType os) {
    if(os==OsType::WINDOWS){
        if(path.find("System32")!=std::string::npos||path.find("Windows")!=std::string::npos) return FolderZone::SYSTEM;
        if(path.find("Program Files")!=std::string::npos||path.find("ProgramData")!=std::string::npos) return FolderZone::PROGRAMS;
        if(path.find("Temp")!=std::string::npos) return FolderZone::TEMP;
        if(path.find("Users")!=std::string::npos) return FolderZone::USER;
        return FolderZone::DATA;
    } else {
        if(path.find("etc")!=std::string::npos||path.find("usr")!=std::string::npos) return FolderZone::SYSTEM;
        if(path.find("var/log")!=std::string::npos) return FolderZone::LOGS;
        if(path.find("tmp")!=std::string::npos) return FolderZone::TEMP;
        if(path.find("opt")!=std::string::npos) return FolderZone::PROGRAMS;
        if(path.find("home")!=std::string::npos) return FolderZone::USER;
        return FolderZone::DATA;
    }
}

std::vector<FileType> WfcGenerator::zoneAllowedTypes(FolderZone z, NodeType sysType) {
    // Firewall: no passive files, no archives
    bool isFirewall = (sysType == NodeType::FIREWALL);
    // Printer: mostly passive, minimal protection
    bool isPrinter  = (sysType == NodeType::PRINTER);

    switch(z) {
    case FolderZone::SYSTEM:
        if(isFirewall) return {FileType::CORE, FileType::ANTIVIRUS, FileType::SUPER_ANTIVIRUS, FileType::SUPERVISOR};
        if(isPrinter)  return {FileType::CORE, FileType::GENERIC};
        return {FileType::CORE, FileType::ANTIVIRUS, FileType::SUPERVISOR, FileType::GENERIC, FileType::LOG};
    case FolderZone::USER:
        if(isFirewall) return {FileType::ANTIVIRUS, FileType::SUPERVISOR};
        if(isPrinter)  return {FileType::GENERIC, FileType::EMAIL, FileType::TEXT};
        return {FileType::TEXT, FileType::EMAIL, FileType::PICTURE, FileType::MUSIC,
                FileType::VIDEO, FileType::GENERIC, FileType::ARCHIVE};
    case FolderZone::DATA:
        if(isFirewall) return {FileType::ANTIVIRUS, FileType::GENERIC};
        if(isPrinter)  return {FileType::GENERIC, FileType::TEXT, FileType::EMAIL};
        return {FileType::TEXT, FileType::EMAIL, FileType::GENERIC, FileType::ARCHIVE, FileType::LOG};
    case FolderZone::LOGS:
        if(isFirewall) return {FileType::LOG, FileType::GENERIC};
        return {FileType::LOG, FileType::GENERIC};
    case FolderZone::PROGRAMS:
        if(isFirewall) return {FileType::ANTIVIRUS, FileType::SUPERVISOR, FileType::GENERIC};
        return {FileType::GENERIC, FileType::ANTIVIRUS};
    case FolderZone::TEMP:
        return {FileType::GENERIC, FileType::LOG};
    }
    return {FileType::GENERIC};
}

// ── OS skeletons ──────────────────────────────────────────────────────────────

static FileNode makeFolder(const std::string& name) {
    FileNode f; f.name=name; f.type=FileType::FOLDER; return f;
}

FileNode WfcGenerator::buildWindowsSkeleton(const std::string& user) {
    FileNode root = makeFolder("C:");
    FileNode win  = makeFolder("Windows");
    win.children.push_back(makeFolder("System32"));
    win.children.push_back(makeFolder("Temp"));
    root.children.push_back(std::move(win));

    FileNode ud = makeFolder(user);
    ud.children.push_back(makeFolder("Desktop"));
    ud.children.push_back(makeFolder("Documents"));
    ud.children.push_back(makeFolder("Downloads"));
    FileNode appData = makeFolder("AppData");
    appData.children.push_back(makeFolder("Roaming"));
    ud.children.push_back(std::move(appData));
    FileNode users = makeFolder("Users");
    users.children.push_back(std::move(ud));
    root.children.push_back(std::move(users));

    root.children.push_back(makeFolder("Program Files"));
    root.children.push_back(makeFolder("ProgramData"));
    return root;
}

FileNode WfcGenerator::buildLinuxSkeleton(const std::string& user) {
    FileNode root = makeFolder("/");
    FileNode etc  = makeFolder("etc");
    etc.children.push_back(makeFolder("ssh"));
    etc.children.push_back(makeFolder("cron.d"));
    root.children.push_back(std::move(etc));

    FileNode hu = makeFolder(user);
    hu.children.push_back(makeFolder("Documents"));
    hu.children.push_back(makeFolder(".config"));
    hu.children.push_back(makeFolder("Downloads"));
    FileNode home = makeFolder("home");
    home.children.push_back(std::move(hu));
    root.children.push_back(std::move(home));

    FileNode var = makeFolder("var");
    var.children.push_back(makeFolder("log"));
    root.children.push_back(std::move(var));
    FileNode usr = makeFolder("usr");
    usr.children.push_back(makeFolder("bin"));
    usr.children.push_back(makeFolder("lib"));
    root.children.push_back(std::move(usr));
    root.children.push_back(makeFolder("tmp"));
    root.children.push_back(makeFolder("opt"));
    return root;
}

FileNode WfcGenerator::buildConsoleSkeleton() {
    FileNode root = makeFolder("system:");
    root.children.push_back(makeFolder("system"));
    root.children.push_back(makeFolder("games"));
    FileNode saves = makeFolder("saves");
    saves.children.push_back(makeFolder("slot1"));
    saves.children.push_back(makeFolder("slot2"));
    root.children.push_back(std::move(saves));
    root.children.push_back(makeFolder("downloads"));
    root.children.push_back(makeFolder("media"));
    return root;
}

// ── WFC file placement ────────────────────────────────────────────────────────

void WfcGenerator::collectFolderPaths(const FileNode& node, const std::string& path,
                                       std::vector<std::string>& out) {
    if (node.type != FileType::FOLDER) return;
    out.push_back(path);
    std::string base = path.empty() ? node.name : path + "/" + node.name;
    for (auto& c : node.children) collectFolderPaths(c, base, out);
}

FileNode* WfcGenerator::findFolder(FileNode& root, const std::string& path) {
    if (path.empty()) return &root;
    FileNode* cur = &root;
    std::istringstream ss(path);
    std::string part;
    while (std::getline(ss, part, '/')) {
        if (part.empty()) continue;
        bool found=false;
        for (auto& ch : cur->children)
            if (ch.type==FileType::FOLDER && ch.name==part) { cur=&ch; found=true; break; }
        if (!found) return cur;
    }
    return cur;
}

void WfcGenerator::wfcPlaceFiles(FileNode& root, NodeType sysType, OsType os,
                                   const std::string& user, SystemData& sys,
                                   float diff, float reward, float env, int& idCtr) {
    // Collect all folder paths
    std::vector<std::string> allPaths;
    collectFolderPaths(root, "", allPaths);

    // WFC state: each folder has a superposition (weights per allowed file type)
    std::vector<FolderSlot> wfcSlots;
    wfcSlots.reserve(allPaths.size());
    for (auto& p : allPaths) {
        FolderSlot s;
        s.path = p;
        s.zone = detectZone(p, os);
        auto allowed = zoneAllowedTypes(s.zone, sysType);
        float w = 1.f / (float)allowed.size();
        for (auto t : allowed) s.domain[t] = w;
        wfcSlots.push_back(std::move(s));
    }

    // WFC constraint propagation helper: after placing a file, reduce affinity
    // for the same type in the same folder and nearby folders (entropy-based spread)
    auto propagate = [&](const std::string& placedPath, FileType ft) {
        for (auto& s : wfcSlots) {
            if (!s.domain.count(ft)) continue;
            // Same folder: stronger reduction
            if (s.path == placedPath)
                s.domain[ft] *= 0.4f;
            // Parent/child: moderate reduction
            else if (s.path.find(placedPath)==0 || placedPath.find(s.path)==0)
                s.domain[ft] *= 0.7f;
        }
    };

    // Picks the best folder for a given file type (highest domain weight)
    auto bestFolder = [&](FileType ft, const std::string& preferPath="") -> std::string {
        float best=-1; std::string pick="";
        for (auto& s : wfcSlots) {
            if (!s.domain.count(ft)) continue;
            float score = s.domain.at(ft);
            // Boost preferred path
            if (!preferPath.empty() && s.path.find(preferPath)!=std::string::npos)
                score *= 1.5f;
            if (score > best) { best=score; pick=s.path; }
        }
        return pick;
    };

    auto placeFile = [&](FileType ft, bool sensitive, int grade, const std::string& avSub,
                          const std::string& preferPath="") {
        std::string folderPath = bestFolder(ft, preferPath);
        FileNode* folder = findFolder(root, folderPath);
        FileNode  file;
        file.type        = ft;
        file.isSensitive = sensitive;
        file.grade       = grade;
        file.avSub       = avSub;
        file.name        = makeFileName(ft, avSub, grade, idCtr++);
        folder->children.push_back(std::move(file));
        propagate(folderPath, ft);
    };

    // -- Wave 1: Mandatory files (WFC enforces placement in correct zones) --

    // Cores (in system zone)
    int coreCount = 1 + (int)(diff * 2.5f);
    if (sysType==NodeType::PRINTER) coreCount=1;
    sys.coreCount = coreCount;
    std::string sysPath = (os==OsType::WINDOWS)?"C:/Windows/System32":"//etc";
    if (sysType==NodeType::CONSOLE) sysPath="system:/system";
    for (int i=0;i<coreCount;++i) placeFile(FileType::CORE,false,1,"",sysPath);

    // Sensitive files (in user zone)
    int sensCount = 1 + (int)(reward * 2.f);
    if (sysType==NodeType::FIREWALL) sensCount=0;
    if (sysType==NodeType::PRINTER)  sensCount=1;
    sys.sensitiveCount = sensCount;
    std::string userPath = (os==OsType::WINDOWS)?("C:/Users/"+user+"/Documents"):("//home/"+user+"/Documents");
    if (sysType==NodeType::CONSOLE) userPath="system:/saves";
    for (int i=0;i<sensCount;++i) {
        FileType ft = rndBool(0.6f) ? FileType::TEXT : FileType::EMAIL;
        placeFile(ft, true, rndInt(1,3), "", userPath);
    }

    // -- Wave 2: Difficulty elements --

    // Antivirus
    int avCount = 0;
    if (sysType==NodeType::FIREWALL) {
        bool boss = sys.bossVariant;
        avCount   = boss ? 1+(int)(diff*3) : 4+(int)(diff*8);
    } else if (sysType!=NodeType::PRINTER) {
        avCount = (int)(diff * 6.f);
    }
    sys.avCount = avCount;
    for (int i=0;i<avCount;++i) {
        std::string sub = s_avTypes[rndInt(0,(int)s_avTypes.size()-1)];
        int grade = (sys.bossVariant && i==0) ? rndInt(2,3) : rndInt(1,3);
        placeFile(FileType::ANTIVIRUS, false, grade, sub, "");
    }

    // Super antivirus (only boss firewalls; consoles can have 1 grade 2-3)
    int savCount = 0;
    if (sysType==NodeType::FIREWALL && sys.bossVariant) {
        savCount = 1;
        std::string sub = s_savTypes[rndInt(0,(int)s_savTypes.size()-1)];
        placeFile(FileType::SUPER_ANTIVIRUS, false, rndInt(2,3), sub, "");
    } else if (sysType==NodeType::CONSOLE && rndBool(0.2f*diff)) {
        savCount=1;
        std::string sub = s_savTypes[rndInt(0,(int)s_savTypes.size()-1)];
        placeFile(FileType::SUPER_ANTIVIRUS, false, rndInt(2,3), sub, "");
    }
    sys.savCount = savCount;

    // Supervisors
    int svCount = (sysType==NodeType::PRINTER)?0:(int)(diff*1.8f);
    sys.supervisorCount = svCount;
    for (int i=0;i<svCount;++i) placeFile(FileType::SUPERVISOR,false,1,"","");

    // -- Wave 3: Content (rewards + environment) --

    // Archives
    int archCount = (sysType==NodeType::FIREWALL)?0:(int)(reward*4.f);
    if (sysType==NodeType::PRINTER) archCount=rndInt(0,2);
    sys.archiveCount = archCount;
    std::string dlPath = (os==OsType::WINDOWS)?("C:/Users/"+user+"/Downloads"):("//home/"+user+"/Downloads");
    if (sysType==NodeType::CONSOLE) dlPath="system:/downloads";
    for (int i=0;i<archCount;++i) placeFile(FileType::ARCHIVE,false,1,"",dlPath);

    // Passive files (environment richness)
    int passiveTotal = (sysType==NodeType::FIREWALL)?2:(5+(int)(env*25.f));
    sys.passiveCount = passiveTotal;
    static const FileType passPool[] = {
        FileType::GENERIC,FileType::TEXT,FileType::EMAIL,
        FileType::PICTURE,FileType::MUSIC,FileType::VIDEO
    };
    int remaining = passiveTotal;
    while (remaining>0) {
        int tokens = std::min(remaining, rndInt(2,6));
        FileType ft = sys.faxVariant
            ? FileType::EMAIL
            : passPool[rndInt(0,5)];
        for (int t=0;t<tokens;++t) {
            std::string pref = (os==OsType::WINDOWS)?("C:/Users/"+user):("//home/"+user);
            if(sysType==NodeType::CONSOLE) pref="system:/media";
            placeFile(ft,false,1,"",pref);
        }
        remaining -= tokens;
    }

    // Log files
    std::string logPath = (os==OsType::WINDOWS)?"C:/Windows/Temp":"//var/log";
    if(sysType==NodeType::CONSOLE) logPath="system:/system";
    int logCount = rndInt(1,3);
    for (int i=0;i<logCount;++i) placeFile(FileType::LOG,false,1,"",logPath);
}

// ── System builder ────────────────────────────────────────────────────────────

SystemData WfcGenerator::buildSystem(NodeType nodeType, const WfcParams& p,
                                      float diff, float reward, float env) {
    (void)p;
    SystemData sys;

    switch(nodeType) {
    case NodeType::SERVER:
        sys.os = OsType::LINUX; break;
    case NodeType::FIREWALL:
        sys.os=OsType::LINUX; sys.bossVariant=rndBool(0.35f); break;
    case NodeType::PRINTER:
        sys.os=OsType::LINUX; sys.faxVariant=rndBool(0.3f); break;
    case NodeType::CONSOLE:
        sys.os=OsType::LINUX; sys.consoleVariant=true; break;
    default:
        sys.os = rndBool(0.45f) ? OsType::LINUX : OsType::WINDOWS; break;
    }

    const std::string user = s_usernames[rndInt(0,(int)s_usernames.size()-1)];

    if      (nodeType==NodeType::CONSOLE) sys.root = buildConsoleSkeleton();
    else if (sys.os==OsType::LINUX)       sys.root = buildLinuxSkeleton(user);
    else                                  sys.root = buildWindowsSkeleton(user);

    int idCtr = 1;
    wfcPlaceFiles(sys.root, nodeType, sys.os, user, sys,
                  diff, reward, env, idCtr);
    return sys;
}

// ── Node naming ───────────────────────────────────────────────────────────────

static std::string nodeName(NodeType t, const std::vector<std::string>& users,
                              const std::vector<std::string>& purposes,
                              std::mt19937& rng) {
    auto ri = [&](int lo, int hi){ return std::uniform_int_distribution<int>(lo,hi)(rng); };
    switch(t) {
    case NodeType::ENTRY_POINT: return "ENTRY";
    case NodeType::COMPUTER:    return "PC-"  + users  [ri(0,(int)users.size()-1)];
    case NodeType::SERVER:      return "SRV-" + purposes[ri(0,(int)purposes.size()-1)];
    case NodeType::FIREWALL:    return "FW-"  + std::to_string(ri(1,4));
    case NodeType::PRINTER:     return "PRN-" + std::to_string(ri(1,3))+"F";
    case NodeType::CONSOLE:     return "CON-" + std::to_string(ri(1,9));
    }
    return "?";
}

// ── Public entry ──────────────────────────────────────────────────────────────

NetworkData WfcGenerator::generate(const WfcParams& p) {
    unsigned int seed = p.seed;
    if (seed==0)
        seed = (unsigned int)std::chrono::steady_clock::now().time_since_epoch().count();
    m_rng.seed(seed);

    const int N = std::clamp(p.nodeCount, 3, 14);
    NetworkData net;

    // Create N placeholder nodes
    for (int i=0;i<N;++i) {
        NetworkNode n; n.id=i; n.type=NodeType::COMPUTER;
        n.name="?"; net.nodes.push_back(n);
    }

    // Build topology (spanning tree + extras)
    buildSpanningTree(net, N);
    addExtraEdges(net, N, p.connectionDensity);
    layoutNodes(net);

    // ── GA phase: evolve node type assignment ──────────────────────
    int outGen=0; float outConv=0.f;
    Chromosome best = gaEvolve(net, p, outGen, outConv);

    // Apply best chromosome via WFC (ensures validity)
    auto types = wfcAssignTypes(net, best.genes);
    for (int i=0;i<N;++i) {
        net.nodes[i].type = types[i];
        net.nodes[i].name = nodeName(types[i], s_usernames, s_serverPurpose, m_rng);
    }

    // Store GA telemetry
    net.fitnessScore  = best.fitness;
    net.diffScore     = best.fDiff;
    net.explScore     = best.fExpl;
    net.progScore     = best.fProg;
    net.gaGenerations = outGen;
    net.gaConvergence = outConv;

    // ── Build systems (WFC file placement per node) ────────────────
    // Per-system difficulty/reward/environment vary by node role + GA influence
    for (auto& node : net.nodes) {
        float base    = best.fDiff;
        float nodeMod = typeWeight(node.type) / 4.f; // 0..1
        float diff    = std::clamp(0.3f*p.targetDifficulty + 0.7f*base*nodeMod, 0.f, 1.f);
        float reward  = std::clamp(p.targetReward   * (1.f - 0.5f*nodeMod), 0.f, 1.f);
        float env     = p.targetEnvironment;
        net.systems[node.id] = buildSystem(node.type, p, diff, reward, env);
    }

    return net;
}

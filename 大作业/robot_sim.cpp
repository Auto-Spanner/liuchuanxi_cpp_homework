// 符号文本机器人导航实验：随机障碍训练与迷宫补充测试
// 全程只操作内存里的字符数组与 Q 表，不涉及任何机械或硬件控制
// 编译：g++ -std=c++14 -O2 -Wall -Wextra robot_sim.cpp -o robot_sim.exe
// 运行：./robot_sim.exe [seed] [n1 n2 ...]

#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>

const int MAXN = 30;
const int MAXCELL = MAXN * MAXN;
const int MAXMAPS = 30;

const int DR[4] = {-1, 0, 1, 0};
const int DC[4] = {0, 1, 0, -1};
const char DIRSYM[4] = {'^', '>', 'v', '<'};

const double GOAL_REWARD = 100.0;
const double STEP_PENALTY = -1.0;
const double HIT_PENALTY = -5.0;
const double ALPHA = 0.2;
const double GAMMA = 0.9;

const double WALL_DENSITY = 0.06;
const int TRAIN_MAPS = 16;
const int VAL_MAPS = 20;
const int TEST_MAPS = 20;
const int MAX_EPISODES = 4500;
const int MIN_EPISODES = 400;
const int EVAL_EVERY = 100;
const int FINETUNE_EPISODES = 400;
const unsigned int DEFAULT_SEED = 20261224;


struct Pos
{
    int r;
    int c;
};


struct Map
{
    int n;
    char cell[MAXN][MAXN];
    Pos start;
    Pos goal;
};


struct Episode
{
    bool success;
    int steps;
    int hits;
    int trailLen;
    Pos trail[MAXCELL];
};


struct CurvePoint
{
    int episode;
    double successRate;
    double avgSteps;
    double avgHits;
    double epsilon;
};


struct SizeReport
{
    int n;
    int trainEpisodes;
    double trainOptimalAvg;
    double valSuccessRate;
    double valAvgSteps;
    double valAvgHits;
    double testSuccessRate;
    double testAvgSteps;
    double testAvgHits;
    int mazeOptimal;
    bool mazeDirectSuccess;
    int mazeDirectSteps;
    int mazeDirectHits;
    int mazeFinetuneSteps;
    int mazeFinetuneHits;
    CurvePoint curve[MAX_EPISODES / EVAL_EVERY + 5];
    int curveCnt;
};


double qTab[MAXN][MAXN][4];


// 包出整数与小数两个随机函数，引擎由调用处传入
int rndInt(int l, int r, std::mt19937 &rng)
{
    std::uniform_int_distribution<int> dist(l, r);
    return dist(rng);
}


double rnd01(std::mt19937 &rng)
{
    std::uniform_real_distribution<double> dist(0.0, 1.0);
    return dist(rng);
}


int aabs(int x)
{
    if (x < 0)
        return -x;
    return x;
}


// 地图初始化：外圈一圈墙，内部全是空地
void initMap(Map &m, int n)
{
    m.n = n;
    for (int r = 0; r < n; ++r)
    {
        for (int c = 0; c < n; ++c)
        {
            if (r == 0 || r == n - 1 || c == 0 || c == n - 1)
                m.cell[r][c] = '#';
            else
                m.cell[r][c] = '.';
        }
    }
    m.start.r = 1;
    m.start.c = 1;
    m.goal.r = n - 2;
    m.goal.c = n - 2;
}


bool inBounds(const Map &m, int r, int c)
{
    return r >= 0 && r < m.n && c >= 0 && c < m.n;
}


char getCell(const Map &m, int r, int c)
{
    if (!inBounds(m, r, c))
        return '#';
    return m.cell[r][c];
}


bool isWall(const Map &m, int r, int c)
{
    return getCell(m, r, c) == '#';
}


void setCell(Map &m, int r, int c, char ch)
{
    if (inBounds(m, r, c))
        m.cell[r][c] = ch;
}


void setStart(Map &m, Pos p)
{
    if (getCell(m, p.r, p.c) == '#')
        setCell(m, p.r, p.c, '.');
    m.start = p;
    setCell(m, p.r, p.c, 'S');
}


void setGoal(Map &m, Pos p)
{
    if (getCell(m, p.r, p.c) == '#')
        setCell(m, p.r, p.c, '.');
    m.goal = p;
    setCell(m, p.r, p.c, 'G');
}


// 手写数组的 BFS 队列，求两点间最短步数，不可达返回 -1
int bfsDist(const Map &m, int sr, int sc, int tr, int tc)
{
    if (isWall(m, sr, sc) || isWall(m, tr, tc))
        return -1;

    int dist[MAXCELL];
    int qr[MAXCELL];
    int qc[MAXCELL];

    for (int i = 0; i < m.n * m.n; ++i)
        dist[i] = -1;

    int head = 0;
    int tail = 0;
    dist[sr * m.n + sc] = 0;
    qr[tail] = sr;
    qc[tail] = sc;
    ++tail;

    while (head < tail)
    {
        int r = qr[head];
        int c = qc[head];
        ++head;

        if (r == tr && c == tc)
            return dist[r * m.n + c];

        for (int k = 0; k < 4; ++k)
        {
            int nr = r + DR[k];
            int nc = c + DC[k];
            if (isWall(m, nr, nc))
                continue;
            int id = nr * m.n + nc;
            if (dist[id] != -1)
                continue;
            dist[id] = dist[r * m.n + c] + 1;
            qr[tail] = nr;
            qc[tail] = nc;
            ++tail;
        }
    }
    return -1;
}


// 随机少量障碍，若起点与终点不连通就重来，多次失败后强制打通一条 L 形通道
void makeRandomMap(Map &m, int n, double density, std::mt19937 &rng)
{
    for (int attempt = 0; attempt < 300; ++attempt)
    {
        initMap(m, n);
        for (int r = 1; r < n - 1; ++r)
        {
            for (int c = 1; c < n - 1; ++c)
            {
                if (rnd01(rng) < density)
                    setCell(m, r, c, '#');
            }
        }
        setStart(m, Pos{1, 1});
        setGoal(m, Pos{n - 2, n - 2});
        if (bfsDist(m, 1, 1, n - 2, n - 2) >= 0)
            return;
    }

    initMap(m, n);
    for (int r = 1; r < n - 1; ++r)
    {
        for (int c = 1; c < n - 1; ++c)
        {
            if (rnd01(rng) < density)
                setCell(m, r, c, '#');
        }
    }
    for (int c = 1; c <= n - 2; ++c)
        setCell(m, 1, c, '.');
    for (int r = 1; r <= n - 2; ++r)
        setCell(m, r, n - 2, '.');
    setStart(m, Pos{1, 1});
    setGoal(m, Pos{n - 2, n - 2});
}


// Fisher-Yates 洗牌，把四个方向打乱
void shuffleDirs(int dirs[4], std::mt19937 &rng)
{
    for (int i = 3; i >= 1; --i)
    {
        int j = rndInt(0, i, rng);
        int t = dirs[i];
        dirs[i] = dirs[j];
        dirs[j] = t;
    }
}


// DFS 递归回溯的完美迷宫，先把内部填满墙再逐格雕通道
void makeMazeMap(Map &m, int n, std::mt19937 &rng)
{
    initMap(m, n);
    for (int r = 1; r < n - 1; ++r)
    {
        for (int c = 1; c < n - 1; ++c)
            setCell(m, r, c, '#');
    }

    int odd[MAXN];
    int oddCnt = 0;
    for (int x = 1; x <= n - 2; x += 2)
    {
        odd[oddCnt] = x;
        ++oddCnt;
    }
    if (oddCnt < 2)
        return;

    bool visited[MAXN][MAXN];
    for (int i = 0; i < oddCnt; ++i)
    {
        for (int j = 0; j < oddCnt; ++j)
            visited[i][j] = false;
    }

    int stkR[MAXCELL];
    int stkC[MAXCELL];
    int top = 0;
    visited[0][0] = true;
    setCell(m, odd[0], odd[0], '.');
    stkR[top] = 0;
    stkC[top] = 0;
    ++top;

    while (top > 0)
    {
        int ci = stkR[top - 1];
        int cj = stkC[top - 1];
        int dirs[4] = {0, 1, 2, 3};
        shuffleDirs(dirs, rng);

        bool moved = false;
        for (int k = 0; k < 4; ++k)
        {
            int d = dirs[k];
            int ni = ci + DR[d];
            int nj = cj + DC[d];
            if (ni < 0 || ni >= oddCnt || nj < 0 || nj >= oddCnt)
                continue;
            if (visited[ni][nj])
                continue;

            int cr = odd[ci];
            int cc = odd[cj];
            int nr = odd[ni];
            int nc = odd[nj];

            setCell(m, cr + DR[d], cc + DC[d], '.');
            setCell(m, nr, nc, '.');
            visited[ni][nj] = true;
            stkR[top] = ni;
            stkC[top] = nj;
            ++top;
            moved = true;
            break;
        }
        if (!moved)
            --top;
    }

    setStart(m, Pos{odd[0], odd[0]});

    int dist[MAXCELL];
    int qr[MAXCELL];
    int qc[MAXCELL];
    for (int i = 0; i < n * n; ++i)
        dist[i] = -1;
    int head = 0;
    int tail = 0;
    Pos s = m.start;
    dist[s.r * n + s.c] = 0;
    qr[tail] = s.r;
    qc[tail] = s.c;
    ++tail;

    Pos far = s;
    while (head < tail)
    {
        int r = qr[head];
        int c = qc[head];
        ++head;
        if (dist[r * n + c] > dist[far.r * n + far.c])
        {
            far.r = r;
            far.c = c;
        }
        for (int k = 0; k < 4; ++k)
        {
            int nr = r + DR[k];
            int nc = c + DC[k];
            if (isWall(m, nr, nc))
                continue;
            int id = nr * n + nc;
            if (dist[id] != -1)
                continue;
            dist[id] = dist[r * n + c] + 1;
            qr[tail] = nr;
            qc[tail] = nc;
            ++tail;
        }
    }
    setGoal(m, far);
}


// 势场先验初始化 Q 表，越靠近目标初始 Q 越高，不编码具体墙的位置
void initPotential(const Map &m)
{
    for (int r = 0; r < m.n; ++r)
    {
        for (int c = 0; c < m.n; ++c)
        {
            for (int a = 0; a < 4; ++a)
            {
                int nr = r + DR[a];
                int nc = c + DC[a];
                int d = aabs(nr - m.goal.r) + aabs(nc - m.goal.c);
                qTab[r][c][a] = -static_cast<double>(d);
            }
        }
    }
}


// 某格四个动作中的最大 Q 值
double maxQAt(int r, int c)
{
    double best = qTab[r][c][0];
    for (int a = 1; a < 4; ++a)
    {
        if (qTab[r][c][a] > best)
            best = qTab[r][c][a];
    }
    return best;
}


// epsilon-greedy，只在可通行的动作里选，并列最优随机打破
int selectAction(const Map &m, int r, int c, bool greedy, double eps,
                 std::mt19937 &rng)
{
    int legal[4];
    int legalCnt = 0;
    for (int a = 0; a < 4; ++a)
    {
        if (!isWall(m, r + DR[a], c + DC[a]))
        {
            legal[legalCnt] = a;
            ++legalCnt;
        }
    }
    if (legalCnt == 0)
        return 0;

    if (!greedy && rnd01(rng) < eps)
    {
        int pick = rndInt(0, legalCnt - 1, rng);
        return legal[pick];
    }

    double best = qTab[r][c][legal[0]];
    for (int i = 1; i < legalCnt; ++i)
    {
        int a = legal[i];
        if (qTab[r][c][a] > best)
            best = qTab[r][c][a];
    }

    int cand[4];
    int candCnt = 0;
    for (int i = 0; i < legalCnt; ++i)
    {
        int a = legal[i];
        if (aabs(qTab[r][c][a] - best) < 1e-12)
        {
            cand[candCnt] = a;
            ++candCnt;
        }
    }
    int pick = rndInt(0, candCnt - 1, rng);
    return cand[pick];
}


// 环境：走一步，返回新位置、奖励、是否到终点、是否撞墙
void envStep(const Map &m, int r, int c, int a,
             Pos &next, double &reward, bool &done, bool &hit)
{
    int nr = r + DR[a];
    int nc = c + DC[a];
    hit = isWall(m, nr, nc);
    if (hit)
    {
        next.r = r;
        next.c = c;
        reward = HIT_PENALTY;
        done = false;
    }
    else
    {
        next.r = nr;
        next.c = nc;
        done = (next.r == m.goal.r && next.c == m.goal.c);
        reward = done ? GOAL_REWARD : STEP_PENALTY;
    }
}


// Q(s,a) <- Q(s,a) + alpha * [ r + gamma * maxQ(s') - Q(s,a) ]
void qUpdate(int r, int c, int a, double reward, Pos s2, bool done)
{
    double target = reward;
    if (!done)
        target = reward + GAMMA * maxQAt(s2.r, s2.c);
    double old = qTab[r][c][a];
    qTab[r][c][a] = old + ALPHA * (target - old);
}


// 从起点跑完一整轮，learn 决定要不要更新 Q 表，record 决定要不要留轨迹
Episode runEpisode(const Map &m, bool greedy, bool learn, double eps,
                   int maxSteps, bool record, std::mt19937 &rng)
{
    Episode res;
    res.success = false;
    res.steps = 0;
    res.hits = 0;
    res.trailLen = 0;

    Pos cur = m.start;
    if (record)
    {
        res.trail[res.trailLen] = cur;
        ++res.trailLen;
    }

    for (int t = 0; t < maxSteps; ++t)
    {
        int r = cur.r;
        int c = cur.c;
        int a = selectAction(m, r, c, greedy, eps, rng);

        Pos next;
        double reward;
        bool done;
        bool hit;
        envStep(m, r, c, a, next, reward, done, hit);

        if (learn)
            qUpdate(r, c, a, reward, next, done);
        cur = next;

        if (record)
        {
            res.trail[res.trailLen] = cur;
            ++res.trailLen;
        }
        ++res.steps;
        if (hit)
            ++res.hits;
        if (done)
        {
            res.success = true;
            break;
        }
    }
    return res;
}


// 在一组地图上用纯贪婪策略评估
void evaluateSet(Map maps[], int cnt, int maxSteps, std::mt19937 &rng,
                 int &succ, double &avgSteps, double &avgHits)
{
    succ = 0;
    int totalSteps = 0;
    int totalHits = 0;
    for (int i = 0; i < cnt; ++i)
    {
        Episode e = runEpisode(maps[i], true, false, 0.0, maxSteps, false, rng);
        if (e.success)
            ++succ;
        totalSteps += e.steps;
        totalHits += e.hits;
    }
    avgSteps = static_cast<double>(totalSteps) / cnt;
    avgHits = static_cast<double>(totalHits) / cnt;
}


const char *dirName(int dr, int dc)
{
    if (dr == -1)
        return "北(^)";
    if (dr == 1)
        return "南(v)";
    if (dc == 1)
        return "东(>)";
    if (dc == -1)
        return "西(<)";
    return "起";
}


void printMap(const Map &m, std::ostream &out)
{
    for (int r = 0; r < m.n; ++r)
    {
        out << "  |";
        for (int c = 0; c < m.n; ++c)
            out << m.cell[r][c];
        out << "|\n";
    }
}


// 画一帧：复制底图，把已走过的空地标记为星号，再覆盖上机器人朝向
void drawFrame(const Map &m, const Episode &e, int upto,
               Pos robot, char sym, std::ostream &out)
{
    char view[MAXN][MAXN];
    for (int r = 0; r < m.n; ++r)
    {
        for (int c = 0; c < m.n; ++c)
            view[r][c] = m.cell[r][c];
    }
    for (int i = 0; i <= upto; ++i)
    {
        Pos p = e.trail[i];
        if (view[p.r][p.c] == '.')
            view[p.r][p.c] = '*';
    }
    if (robot.r >= 0 && robot.c >= 0)
        view[robot.r][robot.c] = sym;

    for (int r = 0; r < m.n; ++r)
    {
        out << "  |";
        for (int c = 0; c < m.n; ++c)
            out << view[r][c];
        out << "|\n";
    }
}


// 逐步文本回放一条轨迹，太长就只留开头与结尾若干帧
void printTrace(const Map &m, const Episode &e, const char *title,
                std::ostream &out)
{
    out << "--- " << title << " ---\n";
    int total = e.trailLen;
    int head = total < 22 ? total : 22;
    int tailStart = head > total - 3 ? head : total - 3;

    for (int k = 0; k < total; ++k)
    {
        if (k >= head && k < tailStart)
        {
            if (k == head)
                out << "  ... 省略中间 " << (tailStart - head) << " 帧 ...\n";
            continue;
        }

        Pos p = e.trail[k];
        int dr = 0;
        int dc = 1;
        if (k > 0)
        {
            dr = p.r - e.trail[k - 1].r;
            dc = p.c - e.trail[k - 1].c;
        }
        char sym = '>';
        if (dr == -1)
            sym = '^';
        else if (dr == 1)
            sym = 'v';
        else if (dc == -1)
            sym = '<';

        out << "[STEP " << k << "] pos=(" << p.r << "," << p.c << ") dir="
            << dirName(dr, dc) << "\n";
        drawFrame(m, e, k, p, sym, out);
    }
    out << "[RESULT] success=" << (e.success ? "true" : "false")
        << " steps=" << e.steps << " hits=" << e.hits << "\n\n";
}


// 单个边长的完整实验：生成地图、训练、同分布评估、迷宫迁移与微调
void runExperiment(int n, SizeReport &rep, std::ostream &log, std::ostream &csv,
                   std::mt19937 &rng)
{
    rep.n = n;
    rep.curveCnt = 0;
    int maxSteps = n * n * 4;
    std::mt19937 evalRng(12345 + n);

    Map trainMaps[TRAIN_MAPS];
    Map valMaps[VAL_MAPS];
    Map testMaps[TEST_MAPS];

    for (int i = 0; i < TRAIN_MAPS; ++i)
        makeRandomMap(trainMaps[i], n, WALL_DENSITY, rng);
    for (int i = 0; i < VAL_MAPS; ++i)
        makeRandomMap(valMaps[i], n, WALL_DENSITY, rng);
    for (int i = 0; i < TEST_MAPS; ++i)
        makeRandomMap(testMaps[i], n, WALL_DENSITY, rng);

    double optSum = 0.0;
    for (int i = 0; i < VAL_MAPS; ++i)
    {
        int d = bfsDist(valMaps[i], valMaps[i].start.r, valMaps[i].start.c,
                        valMaps[i].goal.r, valMaps[i].goal.c);
        optSum += d;
    }
    rep.trainOptimalAvg = optSum / VAL_MAPS;

    log << "========== 边长 N=" << n << " ==========\n";
    log << "[随机障碍] 墙密度=" << WALL_DENSITY
        << " 训练地图=" << TRAIN_MAPS << " 张, 验证地图=" << VAL_MAPS
        << " 张, 测试地图=" << TEST_MAPS << " 张\n";
    log << "[训练地图示例] 起点=" << trainMaps[0].start.r << ","
        << trainMaps[0].start.c
        << " 终点=" << trainMaps[0].goal.r << "," << trainMaps[0].goal.c
        << " 最短路径=" << bfsDist(trainMaps[0], trainMaps[0].start.r,
            trainMaps[0].start.c, trainMaps[0].goal.r, trainMaps[0].goal.c)
        << "\n";
    printMap(trainMaps[0], log);
    log << "\n";

    initPotential(trainMaps[0]);

    int bSucc;
    double bSteps;
    double bHits;
    evaluateSet(valMaps, VAL_MAPS, maxSteps, evalRng, bSucc, bSteps, bHits);
    log << "[训练前 · 势场先验(贪婪)] 验证集成功率=" << std::fixed
        << std::setprecision(2) << static_cast<double>(bSucc) / VAL_MAPS
        << " 平均步数=" << std::setprecision(1) << bSteps
        << " 平均撞墙=" << bHits << "\n";
    log << "[训练目标] 经 Q-learning 优化绕障与步数，逼近理论最优 "
        << std::setprecision(1) << rep.trainOptimalAvg << " 步\n\n";

    int valSucc = 0;
    double valSteps = 0.0;
    double valHits = 0.0;
    rep.trainEpisodes = 0;

    for (int ep = 1; ep <= MAX_EPISODES; ++ep)
    {
        double eps = std::pow(0.999, ep);
        if (eps < 0.05)
            eps = 0.05;
        int pick = rndInt(0, TRAIN_MAPS - 1, rng);
        runEpisode(trainMaps[pick], false, true, eps, maxSteps, false, rng);

        if (ep % EVAL_EVERY == 0)
        {
            evaluateSet(valMaps, VAL_MAPS, maxSteps, evalRng,
                        valSucc, valSteps, valHits);
            CurvePoint cp;
            cp.episode = ep;
            cp.successRate = static_cast<double>(valSucc) / VAL_MAPS;
            cp.avgSteps = valSteps;
            cp.avgHits = valHits;
            cp.epsilon = eps;
            rep.curve[rep.curveCnt] = cp;
            ++rep.curveCnt;

            csv << n << "," << ep << "," << std::fixed << std::setprecision(3)
                << cp.successRate << "," << cp.avgSteps << "," << cp.avgHits
                << "," << cp.epsilon << "\n";
            rep.trainEpisodes = ep;

            if (ep >= MIN_EPISODES && cp.successRate >= 0.98 &&
                cp.avgSteps <= rep.trainOptimalAvg * 1.06)
                break;
        }
    }

    double lastEps = 0.0;
    if (rep.curveCnt > 0)
        lastEps = rep.curve[rep.curveCnt - 1].epsilon;
    log << "[训练收敛] 轮数=" << rep.trainEpisodes
        << " 最终epsilon=" << std::fixed << std::setprecision(3) << lastEps
        << "\n";
    log << "[训练曲线] 每100轮在验证集上贪婪评估: episode, 成功率, 平均步数, 平均撞墙, epsilon\n";
    for (int i = 0; i < rep.curveCnt; ++i)
    {
        if (i % 3 != 0 && i + 1 != rep.curveCnt)
            continue;
        CurvePoint cp = rep.curve[i];
        log << "  ep=" << std::setw(4) << cp.episode
            << "  succ=" << std::setprecision(2) << cp.successRate
            << "  avgSteps=" << std::setw(6) << std::setprecision(1) << cp.avgSteps
            << "  avgHits=" << std::setw(6) << cp.avgHits
            << "  eps=" << std::setprecision(3) << cp.epsilon << "\n";
    }
    log << "\n";

    rep.valSuccessRate = static_cast<double>(valSucc) / VAL_MAPS;
    rep.valAvgSteps = valSteps;
    rep.valAvgHits = valHits;
    log << "[同分布·验证集] 成功率=" << std::setprecision(2) << rep.valSuccessRate
        << " 平均步数=" << std::setprecision(1) << rep.valAvgSteps
        << " 理论最优平均步数=" << rep.trainOptimalAvg << "\n";

    int genSucc;
    evaluateSet(testMaps, TEST_MAPS, maxSteps, evalRng, genSucc,
                rep.testAvgSteps, rep.testAvgHits);
    rep.testSuccessRate = static_cast<double>(genSucc) / TEST_MAPS;
    log << "[同分布·未见测试集] 成功率=" << std::setprecision(2)
        << rep.testSuccessRate
        << " 平均步数=" << std::setprecision(1) << rep.testAvgSteps
        << " 平均撞墙=" << rep.testAvgHits << "\n\n";

    Episode demo = runEpisode(valMaps[0], true, false, 0.0, maxSteps, true, evalRng);
    printTrace(valMaps[0], demo, "随机障碍 · 贪婪策略回放(验证集样例)", log);

    Map maze;
    makeMazeMap(maze, n, rng);
    rep.mazeOptimal = bfsDist(maze, maze.start.r, maze.start.c,
                              maze.goal.r, maze.goal.c);
    log << "[迷宫障碍地图] 起点=" << maze.start.r << "," << maze.start.c
        << " 终点=" << maze.goal.r << "," << maze.goal.c
        << " 最短路径=" << rep.mazeOptimal << "\n";
    printMap(maze, log);
    log << "\n";

    Episode mazeEval = runEpisode(maze, true, false, 0.0, maxSteps, true, evalRng);
    rep.mazeDirectSuccess = mazeEval.success;
    rep.mazeDirectSteps = mazeEval.steps;
    rep.mazeDirectHits = mazeEval.hits;
    printTrace(maze, mazeEval, "迷宫障碍 · 直接迁移（未重新训练）", log);

    for (int ep = 1; ep <= FINETUNE_EPISODES; ++ep)
        runEpisode(maze, false, true, 0.15, maxSteps, false, rng);

    Episode mazeFine = runEpisode(maze, true, false, 0.0, maxSteps, true, evalRng);
    rep.mazeFinetuneSteps = mazeFine.steps;
    rep.mazeFinetuneHits = mazeFine.hits;
    log << "[迷宫微调] 追加训练 " << FINETUNE_EPISODES << " 轮后: success="
        << (mazeFine.success ? "true" : "false")
        << " steps=" << mazeFine.steps << " hits=" << mazeFine.hits
        << " (最短路径=" << rep.mazeOptimal << ")\n\n";
}


void parseArgs(int argc, char **argv, unsigned int &seed,
               int sizes[], int &sizeCnt)
{
    seed = DEFAULT_SEED;
    int fallback[3] = {8, 12, 16};
    sizeCnt = 3;
    for (int i = 0; i < 3; ++i)
        sizes[i] = fallback[i];

    if (argc >= 2)
        seed = static_cast<unsigned int>(std::strtoul(argv[1], nullptr, 10));

    if (argc >= 3)
    {
        sizeCnt = 0;
        for (int i = 2; i < argc; ++i)
        {
            int n = static_cast<int>(std::strtol(argv[i], nullptr, 10));
            if (n >= 5 && sizeCnt < MAXMAPS)
            {
                sizes[sizeCnt] = n;
                ++sizeCnt;
            }
        }
        if (sizeCnt == 0)
        {
            sizeCnt = 3;
            for (int i = 0; i < 3; ++i)
                sizes[i] = fallback[i];
        }
    }
}


void printHeader(unsigned int seed, int sizes[], int sizeCnt)
{
    std::cout << "========================================================\n";
    std::cout << " 符号文本机器人导航实验 (C++ / Q-learning / 无机械控制)\n";
    std::cout << " 随机种子=" << seed << "  边长=";
    for (int i = 0; i < sizeCnt; ++i)
    {
        std::cout << sizes[i];
        if (i + 1 < sizeCnt)
            std::cout << ", ";
    }
    std::cout << "\n========================================================\n\n";
}


void printSummary(SizeReport reports[], int cnt)
{
    std::cout << "================ 汇总对比 ================\n";
    std::cout << std::left << std::setw(4) << "N"
              << std::setw(8) << "收敛轮"
              << std::setw(10) << "最优步均"
              << std::setw(12) << "验证成功"
              << std::setw(12) << "测试成功"
              << std::setw(10) << "迷宫最优"
              << std::setw(12) << "迷宫迁移"
              << std::setw(11) << "迷宫微调"
              << "\n";
    for (int i = 0; i < cnt; ++i)
    {
        SizeReport r = reports[i];
        std::cout << std::left << std::setw(4) << r.n
                  << std::setw(8) << r.trainEpisodes
                  << std::setw(10) << std::fixed << std::setprecision(1)
                  << r.trainOptimalAvg
                  << std::setw(12) << std::setprecision(2) << r.valSuccessRate
                  << std::setw(12) << r.testSuccessRate
                  << std::setw(10) << r.mazeOptimal
                  << std::setw(12) << (r.mazeDirectSuccess ? "成功" : "失败")
                  << std::setw(11) << r.mazeFinetuneSteps
                  << "\n";
    }
    std::cout << "\n训练曲线已写入 results/experiment_data.csv\n";
}


int main(int argc, char **argv)
{
    unsigned int seed;
    int sizes[MAXMAPS];
    int sizeCnt;
    parseArgs(argc, argv, seed, sizes, sizeCnt);
    std::mt19937 trainRng(seed);
    printHeader(seed, sizes, sizeCnt);

    std::ofstream csv("results/experiment_data.csv");
    if (!csv)
    {
        std::cerr << "无法创建 results/experiment_data.csv（请从工程根目录运行）\n";
        return 1;
    }
    csv << "n,episode,val_success_rate,val_avg_steps,val_avg_hits,epsilon\n";

    SizeReport reports[MAXMAPS];
    for (int i = 0; i < sizeCnt; ++i)
        runExperiment(sizes[i], reports[i], std::cout, csv, trainRng);
    csv.close();

    printSummary(reports, sizeCnt);
    return 0;
}

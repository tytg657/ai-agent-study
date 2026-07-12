#pragma GCC optimize("O3,unroll-loops")
#pragma GCC target("avx2,bmi,bmi2,lzcnt,popcnt")
#include <string>
#include <cstring>
#include <cmath>
#include <cstdlib>
#include <algorithm>
#include<chrono>
#include<random>
#include<ctime>
#include<iostream>


using namespace std;
using namespace chrono;

const int board_size = 9;
const int dx[] = { -1,1,0,0 };
const int dy[] = { 0,0,-1,1 };



const double weight[board_size][board_size] = {//权重.
	{9, 8, 7, 6, 5, 6, 7, 8, 9},
	{8, 7, 6, 5, 4, 5, 6, 7, 8},
	{7, 6, 5, 4, 3, 4, 5, 6, 7},
	{6, 5, 4, 3, 2, 3, 4, 5, 6},
	{5, 4, 3, 2, 1, 2, 3, 4, 5},
	{6, 5, 4, 3, 2, 3, 4, 5, 6},
	{7, 6, 5, 4, 3, 4, 5, 6, 7},
	{8, 7, 6, 5, 4, 5, 6, 7, 8},
	{9, 8, 7, 6, 5, 6, 7, 8, 9}
};

struct state {
	int board[board_size][board_size] ;
	int player;

	state() {
		memset(board, 0, sizeof(board));
	}


	inline bool Isinboard(int x, int y) const{
		return x >= 0 && x < board_size && y >= 0 && y < board_size;
	}

	//气的判断。

	bool Isyouqi(int x, int y,bool vis[board_size][board_size]) const {
		int color = board[x][y];
		vis[x][y] = true;

		for (int d = 0; d < 4; d++) {
			int nx = x + dx[d], ny = y + dy[d];
			if (!Isinboard(nx, ny)) continue;//相邻点不在棋盘内，跳过。
			if (board[nx][ny] == 0) return true;      // 相邻空位 → 有气
			if (board[nx][ny] == color && !vis[nx][ny]) {
				if (Isyouqi(nx, ny,vis))return true;
			}
		}
		return false;
	}
	//判断下棋位置合不合法。
	bool Isvalidplace(int x, int y) const{
		if (x < 0 || y < 0) return false;
		if (board[x][y] != 0)return false;//位置不能有棋子

		const_cast<state*>(this)->board[x][y] = player;//先假如下在这里。
		bool self_vis[board_size][board_size] = { false };

		if (!Isyouqi(x, y,self_vis)) {//检查会不会自杀。
			const_cast<state*>(this)->board[x][y] = 0;
			return false;
		}

		for (int i = 0;i < 4;i++) {//检查是否会吃子，如果吃子就不下这里。
			int nx = x + dx[i];
			int ny = y + dy[i];
			if (Isinboard(nx, ny) && board[nx][ny] == -player) {
				bool opp_vis[board_size][board_size] = { false };
				if (!Isyouqi(nx, ny,opp_vis)) {//对方没气了。
					const_cast<state*>(this)->board[x][y] = 0;
					return false;
				}
			}

		}

		const_cast<state*>(this)->board[x][y] = 0;//检查通过，但是这只是判断不是真的下子，所以归零。
		return true;

	}

	

	/*  放弃原有的state s = nextstate(p)写法增加新状态，改用applymove在当前状态直接修改，时间复杂度从O(81)变为O(1).
	state nextstate(pair<int, int>  p) {//棋盘的下一个状态。
		state s = *this;
		s.board[p.first][p.second] = player;
		s.player *= -1;
		return s;
	}
	*/

	void applymove(int mx,int my) {
		board[mx][my] = player;
		player *= -1;
	}

};



struct node {
	int parent;
	int cplayer;
	int child_1;
	int next_child;

	int h_score;

	int X, Y; //父节点走到该节点的走法。

	int num ;//访问次数。
	double value ;//总价值。

	int untried[81][2];
	int untried_num;

	//由于使用的是节点池，没有动态分配内存，那么使用构造函数的初始化就不好用了，单独创建一个初始化的函数。
	void  init_node(int pa, int mx, int my,const state& q) {
		parent = pa;
		X = mx;
		Y = my;
		num = 0;
		value = 0.0;
		cplayer = q.player;

		if (mx != -1 && my != -1) {
			h_score = weight[mx][my];
		}
		else {
			h_score = 0;
		}
		
		child_1 = -1;
		next_child = -1;

		untried_num = 0;

		for (int i = 0;i < board_size;i++) {
			for (int j = 0;j < board_size;j++) {
				if (q.board[i][j] == 0 && q.Isvalidplace(i, j)) {					
					untried[untried_num][0] = i;
					untried[untried_num++][1] = j;
				}
			}
		}
	}
};


const int max_nodes = 80000;
node node_pool[max_nodes];
int node_num = 0;

//分配节点。并返回新节点的下标。
inline int new_node(int p, int x, int y,const  state& sta) {
	if (node_num >= max_nodes)return -1;
	int id = node_num++;
	node_pool[id].init_node(p, x, y, sta);
	return id;
}


mt19937 rng(1337);


struct MCTS {

	const double C = 1.0;
	const double B = 3.0;

	int select(int id) const{//选择

		int best_child = -1;
		double best_score = -1e9;

		int child = node_pool[id].child_1;

		while (child != -1) {
			double score = node_pool[child].value / (node_pool[child].num + 1e-8) + C * sqrt(log((node_pool[id].num + 1) / (node_pool[child].num + 1e-8))) + (B* node_pool[child].h_score) / (node_pool[child].num + 1.0);
			if (score > best_score) {
				best_score = score;
				best_child = child;
			}
			child = node_pool[child].next_child;

		}

		return best_child;

	}

	int expand(int id, state& sta) {//因为下面使用了applymove，所以用引用保证函数外那个状态跟着变。
		int idx = rng() % node_pool[id].untried_num;
		int mx = node_pool[id].untried[idx][0];
		int my = node_pool[id].untried[idx][1];

		//这里，由于中间随机选了一个未扩展的点下标，为了减少复杂度，直接将最末尾的移过来，然后将未尝试数-1就能避免再次使用末尾数。
		node_pool[id].untried_num--;
		node_pool[id].untried[idx][0] = node_pool[id].untried[node_pool[id].untried_num][0];
		node_pool[id].untried[idx][1] = node_pool[id].untried[node_pool[id].untried_num][1];


		sta.applymove(mx,my);
		int child_id = new_node(id, mx, my, sta);//将下了新位置的状态之后的节点存入。

		if (child_id != -1) {
			node_pool[child_id].next_child = node_pool[id].child_1;//往链表头插入，最终可能呈现的链表下标是从大到小。
			node_pool[id].child_1 = child_id;//因为每增加一个节点，节点池的下标就往后移，也就是child_id越来越大.
			return child_id;
		}

		return id;//当无法创建新的子节点时（即节点池已满，allocateNode 返回 -1），返回传入的原始节点 node_id。
	}


	//判断是不是填真眼（被自己围住的眼）
	inline bool isowneye(int mx,int my, int player, state& sta) const{
		for (int i = 0;i < 4;i++) {
			int nx = mx + dx[i];
			int ny = my + dy[i];
			if (sta.Isinboard(nx, ny) && sta.board[nx][ny] != player) {
				return false;
			}
		}
		return true;
	}


	int simulate(state s) const{//由于是模拟，不能让函数外状态改变，所以传形参。
		int  empty[81][2];
		int  empty_num = 0;

		for (int i = 0;i < board_size;i++) {
			for (int j = 0;j < board_size;j++) {
				if (s.board[i][j] == 0) {
					empty[empty_num][0] = i;
					empty[empty_num++][1] = j;
				}
			}
		}

		while (empty_num > 0) {

			int start_id = rng() % empty_num;
			int best_id = -1;

			for (int k = 0;k < empty_num;k++) {
				int id = (start_id + k) % empty_num;
				if (!isowneye(empty[id][0],empty[id][1], s.player, s)) {
					if (s.Isvalidplace(empty[id][0], empty[id][1])) {
						best_id = id;
						break;
					}
				}
			}

			if (best_id == -1) {
				for (int k = 0;k < empty_num;k++) {
					int id = (start_id + k) % empty_num;
					if (s.Isvalidplace(empty[id][0], empty[id][1])) {
						best_id = id;
						break;
					}
				}
			}

			if (best_id != -1) {
				s.applymove(empty[best_id][0], empty[best_id][1]);//下棋，棋手转换。

				empty[best_id][0] = empty[empty_num - 1][0];
				empty[best_id][1] = empty[empty_num - 1][1];
				empty_num--;

			}
			else  break;//该棋手没能下棋，表明他输了，对手赢了，退出循环，返回对手。

		}
		return -s.player;

	}



	void back(int id, int winner) {//返回模拟结果。
		while (id != -1) {
			node_pool[id].num++;//加访问次数。
			if (winner == -node_pool[id].cplayer) {//胜者是下了棋之后得到的这个节点。
				node_pool[id].value += 1.0;
			}//将最终结果上传
			id = node_pool[id].parent;

		}
	}

	pair<int, int> mcts(state& rootstate, double timelimit_sec ) {
		node_num = 0;
		int root_id = new_node(-1, -1,-1, rootstate);

		clock_t starttime = clock();
		double timelimit = timelimit_sec * CLOCKS_PER_SEC;
		int iterations = 0;

		while (1) {
			if ((iterations & 15) == 0) {
				if ((clock() - starttime) > timelimit) break;
			}

			int id = root_id;
			state state1 = rootstate;

			while (node_pool[id].untried_num == 0 && node_pool[id].child_1 != -1) {//选择
				id = select(id);
				state1.applymove(node_pool[id].X,node_pool[id].Y);//由于每次循环state1的状态都会变成初始状态，所以选择的时候也要对其更改。

			}

			if (node_pool[id].untried_num > 0) {
				id = expand(id, state1);
			}//扩展

			int winner = simulate(state1);//模拟一次

			back(id, winner);//返回结果。
			iterations++;

		}

		int bestidx = -1;
		int maxnum = -1;

		int child = node_pool[root_id].child_1;
		while (child != -1) {
			if (node_pool[child].num > maxnum) {
				maxnum = (int)node_pool[child].num;
				bestidx = child;
			}
			child = node_pool[child].next_child;
		}

		if (bestidx != -1) {
			return { node_pool[bestidx].X, node_pool[bestidx].Y };
		}



		// 3. 最终兜底：如果时间不够导致没有扩展完且连孩子都没有，则选第一个未尝试的走法——一般来说用不上
		if (node_pool[root_id].untried_num > 0) {
			return { node_pool[root_id].untried[0][0], node_pool[root_id].untried[0][1] };
		}
		return { 0,0 };
	}

};

int main()
{
	ios::sync_with_stdio(false);
	cin.tie(0);
	
	rng.seed((unsigned)time(nullptr));


	int board[9][9] = { 0 };
	int x, y, n;
	cin >> n;
	for (int i = 0; i < n - 1; i++)
	{
		cin >> x >> y; if (x != -1) board[x][y] = 1;	//对方
		cin >> x >> y; if (x != -1) board[x][y] = -1; //我方
	}
	cin >> x >> y;  if (x != -1) board[x][y] = 1;	//对方

	//此时board[][]里存储的就是当前棋盘的所有棋子信息,x和y存的是对方最近一步下的棋


	/************************************************************************************/
	/***********在下面填充你的代 码，决策结果（本方将落子的位置）存入new_x和new_y中****************/
	state currentstate;

	for (int i = 0; i < 9; i++) {
		for (int j = 0; j < 9; j++) {
			currentstate.board[i][j] = board[i][j];
		}
	}
	currentstate.player = -1;

	MCTS work;
	pair<int, int> myway = work.mcts(currentstate, 0.85);

	int new_x = myway.first, new_y = myway.second;

	if (new_x == -1) {
		new_x = -1;
		new_y = -1;
	}
	/***********在上方填充你的代码，决策结果（本方将落子的位置）存入new_x和new_y中****************/
	/************************************************************************************/



	cout << new_x << ' ' << new_y << endl;
	return 0;
}
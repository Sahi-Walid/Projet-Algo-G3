#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <unordered_map>
#include <algorithm>
#include <stack>
#include <queue>
#include <chrono>
#include <iomanip>
#include <cmath>

using namespace std;
using Clock = chrono::steady_clock;

const double TIME_LIMIT = 0.05;
const size_t NODE_LIMIT = 100000;
const long long DP_LIMIT = 5000000;
const int REPEATS = 3;                 // moyenne de 3 executions pour les temps

struct Item { int id, weight; long long profit; };
struct Instance {
    string id, family;
    int n = 0, replicate = 0, capacity = 0;
    vector<Item> items;
};
struct Answer {
    string status = "OK";
    long long profit = 0;
    vector<int> selected;
    double timeMs = 0.0;
    size_t memBytes = 0;               // [AJOUT] memoire auxiliaire estimee (octets)
};
struct Node { int level, weight; long long profit; vector<int> selected; };

vector<string> splitCSV(const string& line) {
    vector<string> fields; string field; stringstream ss(line);
    while (getline(ss, field, ',')) fields.push_back(field);
    return fields;
}

string suffixFromFolder(const string& folder) {
    size_t p = folder.find_last_of("/\\");
    string name = p == string::npos ? folder : folder.substr(p + 1);
    const string prefix = "knapsack_";
    return name.find(prefix) == 0 ? name.substr(prefix.size()) : "";
}

bool readInstances(const string& folder, vector<Instance>& data) {
    string suffix = suffixFromFolder(folder);
    if (suffix.empty()) return false;
    string a = folder + "/instances_" + suffix + ".csv";
    string b = folder + "/items_" + suffix + ".csv";
    ifstream fi(a.c_str()), ft(b.c_str());
    if (!fi || !ft) { cerr << "Cannot open: " << folder << '\n'; return false; }

    unordered_map<string, size_t> position;
    string line; getline(fi, line);
    while (getline(fi, line)) {
        if (line.empty()) continue;
        vector<string> f = splitCSV(line);
        if (f.size() < 5) continue;
        Instance x; x.id=f[0]; x.family=f[1]; x.n=stoi(f[2]);
        x.replicate=stoi(f[3]); x.capacity=stoi(f[4]);
        position[x.id]=data.size(); data.push_back(x);
    }
    getline(ft, line);
    while (getline(ft, line)) {
        if (line.empty()) continue;
        vector<string> f=splitCSV(line);
        if (f.size()<4) continue;
        unordered_map<string,size_t>::const_iterator it=position.find(f[0]);
        if (it==position.end()) continue;
        Item x; x.id=stoi(f[1]); x.weight=stoi(f[2]); x.profit=stoll(f[3]);
        data[it->second].items.push_back(x);
    }
    for (size_t i=0;i<data.size();++i)
        sort(data[i].items.begin(),data[i].items.end(),
             [](const Item& x,const Item& y){return x.id<y.id;});
    return true;
}

bool expired(Clock::time_point start) {
    return chrono::duration<double>(Clock::now()-start).count() >= TIME_LIMIT;
}
void setTime(Answer& a, Clock::time_point start) {
    a.timeMs=chrono::duration<double,milli>(Clock::now()-start).count();
}

// 1. Recursive DFS
void dfsRec(const Instance& x,int i,int w,long long p,vector<int>& chosen,
            Answer& best,Clock::time_point start,size_t& visited,bool& stop) {
    if(stop) return;
    if(++visited>NODE_LIMIT || expired(start)){stop=true;return;}
    if(i==(int)x.items.size()) {
        if(p>best.profit){best.profit=p;best.selected=chosen;}
        return;
    }
    const Item& item=x.items[i];
    if(w+item.weight<=x.capacity) {
        chosen.push_back(item.id);
        dfsRec(x,i+1,w+item.weight,p+item.profit,chosen,best,start,visited,stop);
        chosen.pop_back();
    }
    dfsRec(x,i+1,w,p,chosen,best,start,visited,stop);
}
Answer solveRecursiveDFS(const Instance& x) {
    Answer a; Clock::time_point start=Clock::now(); vector<int> chosen;
    size_t visited=0; bool stop=false;
    dfsRec(x,0,0,0,chosen,a,start,visited,stop);
    if(stop)a.status="LIMIT_REACHED"; setTime(a,start);
    a.memBytes = x.items.size()*sizeof(int);   // [AJOUT] vecteur "chosen" (profondeur n)
    return a;
}

// 2. Iterative DFS using a stack
Answer solveIterativeDFS(const Instance& x) {
    Answer a; Clock::time_point start=Clock::now(); stack<Node> todo;
    Node first; first.level=0; first.weight=0; first.profit=0; todo.push(first);
    size_t visited=0, peak=1;                  // [AJOUT] pic de la pile
    while(!todo.empty()) {
        if(visited>=NODE_LIMIT || expired(start)){a.status="LIMIT_REACHED";break;}
        if(todo.size()>peak)peak=todo.size();  // [AJOUT]
        Node cur=todo.top();todo.pop();++visited;
        if(cur.level==(int)x.items.size()) {
            if(cur.profit>a.profit){a.profit=cur.profit;a.selected=cur.selected;}
            continue;
        }
        const Item& item=x.items[cur.level];
        Node no=cur;no.level++;todo.push(no);
        if(cur.weight+item.weight<=x.capacity) {
            Node yes=cur;yes.level++;yes.weight+=item.weight;yes.profit+=item.profit;
            yes.selected.push_back(item.id);todo.push(yes);
        }
    }
    if(todo.size()>peak)peak=todo.size();      // [AJOUT]
    a.memBytes = peak*sizeof(Node);            // [AJOUT]
    setTime(a,start);return a;
}

// 3. BFS using a queue
Answer solveBFS(const Instance& x) {
    Answer a;Clock::time_point start=Clock::now();queue<Node> todo;
    Node first;first.level=0;first.weight=0;first.profit=0;todo.push(first);
    size_t visited=0, peak=1;                  // [AJOUT] pic de la file
    while(!todo.empty()) {
        if(visited>=NODE_LIMIT || expired(start)){a.status="LIMIT_REACHED";break;}
        if(todo.size()>peak)peak=todo.size();  // [AJOUT]
        Node cur=todo.front();todo.pop();++visited;
        if(cur.level==(int)x.items.size()) {
            if(cur.profit>a.profit){a.profit=cur.profit;a.selected=cur.selected;}
            continue;
        }
        const Item& item=x.items[cur.level];
        Node no=cur;no.level++;todo.push(no);
        if(cur.weight+item.weight<=x.capacity) {
            Node yes=cur;yes.level++;yes.weight+=item.weight;yes.profit+=item.profit;
            yes.selected.push_back(item.id);todo.push(yes);
        }
    }
    if(todo.size()>peak)peak=todo.size();      // [AJOUT]
    a.memBytes = peak*sizeof(Node);            // [AJOUT]
    setTime(a,start);return a;
}

// 4. Top-Down DP
long long topDown(const Instance& x,int i,int cap,vector<vector<long long> >& memo) {
    if(i==(int)x.items.size() || cap<=0)return 0;
    if(memo[i][cap]!=-1)return memo[i][cap];
    long long no=topDown(x,i+1,cap,memo),yes=0;
    if(x.items[i].weight<=cap)
        yes=x.items[i].profit+topDown(x,i+1,cap-x.items[i].weight,memo);
    return memo[i][cap]=max(no,yes);
}
Answer solveTopDown(const Instance& x) {
    Answer a;Clock::time_point start=Clock::now();int n=(int)x.items.size();
    if((long long)n*(x.capacity+1LL)>DP_LIMIT){a.status="SKIPPED_RESOURCE_LIMIT";setTime(a,start);return a;}
    vector<vector<long long> > memo(n,vector<long long>(x.capacity+1,-1));
    a.memBytes = (size_t)n*(x.capacity+1)*sizeof(long long);   // [AJOUT] tableau memo
    a.profit=topDown(x,0,x.capacity,memo);
    int cap=x.capacity;
    for(int i=0;i<n && cap>=0;++i) {
        long long no=(i+1<n)?topDown(x,i+1,cap,memo):0;
        long long yes=-1;
        if(x.items[i].weight<=cap) {
            long long rest=(i+1<n)?topDown(x,i+1,cap-x.items[i].weight,memo):0;
            yes=x.items[i].profit+rest;
        }
        if(yes>no){a.selected.push_back(x.items[i].id);cap-=x.items[i].weight;}
    }
    setTime(a,start);return a;
}

// 5. Bottom-Up DP
Answer solveBottomUp(const Instance& x) {
    Answer a;Clock::time_point start=Clock::now();int n=(int)x.items.size();
    if((long long)(n+1)*(x.capacity+1LL)>DP_LIMIT){a.status="SKIPPED_RESOURCE_LIMIT";setTime(a,start);return a;}
    vector<vector<long long> > dp(n+1,vector<long long>(x.capacity+1,0));
    a.memBytes = (size_t)(n+1)*(x.capacity+1)*sizeof(long long);   // [AJOUT] tableau dp
    for(int i=1;i<=n;++i) {
        const Item& item=x.items[i-1];
        for(int c=0;c<=x.capacity;++c) {
            dp[i][c]=dp[i-1][c];
            if(item.weight<=c)dp[i][c]=max(dp[i][c],item.profit+dp[i-1][c-item.weight]);
        }
    }
    a.profit=dp[n][x.capacity];int c=x.capacity;
    for(int i=n;i>=1;--i)if(dp[i][c]!=dp[i-1][c]) {
        a.selected.push_back(x.items[i-1].id);c-=x.items[i-1].weight;
    }
    reverse(a.selected.begin(),a.selected.end());setTime(a,start);return a;
}

// 6-8. Fractional greedy strategies: 1=value, 2=lightest, 3=ratio
vector<Item> orderedItems(const Instance& x,int strategy) {
    vector<Item> v=x.items;
    if(strategy==1)sort(v.begin(),v.end(),[](const Item&a,const Item&b){return a.profit>b.profit;});
    else if(strategy==2)sort(v.begin(),v.end(),[](const Item&a,const Item&b){return a.weight<b.weight;});
    else sort(v.begin(),v.end(),[](const Item&a,const Item&b){
        double ra=a.weight>0?(double)a.profit/a.weight:0;
        double rb=b.weight>0?(double)b.profit/b.weight:0;return ra>rb;});
    return v;
}
Answer solveFractional(const Instance& x,int strategy) {
    Answer a;Clock::time_point start=Clock::now();vector<Item> v=orderedItems(x,strategy);
    int remaining=x.capacity;double profit=0;
    for(size_t i=0;i<v.size() && remaining>0;++i) {
        if(v[i].weight<=0 || v[i].profit<=0)continue;
        double fraction=min(1.0,(double)remaining/v[i].weight);
        profit+=v[i].profit*fraction;a.selected.push_back(v[i].id);
        remaining-=(int)ceil(v[i].weight*fraction-1e-10);
    }
    a.profit=(long long)llround(profit*1000000.0);setTime(a,start);
    a.memBytes = x.items.size()*sizeof(Item);  // [AJOUT] copie triee
    return a;
}
string fractionalSelection(const Instance& x,int strategy) {
    vector<Item> v=orderedItems(x,strategy);int remaining=x.capacity;
    ostringstream out;out<<fixed<<setprecision(6);bool first=true;
    for(size_t i=0;i<v.size() && remaining>0;++i) {
        if(v[i].weight<=0 || v[i].profit<=0)continue;
        double fraction=min(1.0,(double)remaining/v[i].weight);
        if(!first)out<<';';out<<v[i].id<<':'<<fraction;first=false;
        remaining-=(int)ceil(v[i].weight*fraction-1e-10);
    }
    return out.str();
}

// [AJOUT] Repete l'execution REPEATS fois et retourne le temps moyen.
// Les executions arretees par une limite ne sont pas repetees.
template<class F>
Answer repeatRun(F f) {
    Answer a = f();
    if (a.status != "OK") return a;
    double total = a.timeMs;
    for (int r = 1; r < REPEATS; ++r) total += f().timeMs;
    a.timeMs = total / REPEATS;
    return a;
}

void writeRow(ofstream& out,const Instance& x,const string& name,
              const Answer& a,const string& fractional="") {
    out<<x.id<<','<<x.family<<','<<x.n<<','<<x.capacity<<','<<name<<','
       <<a.status<<',';
    if(name.find("Fractional_")==0)out<<fixed<<setprecision(6)<<(double)a.profit/1000000.0;
    else out<<a.profit;
    out<<','<<fixed<<setprecision(3)<<a.timeMs<<','<<a.memBytes<<',';   // [AJOUT] memory_bytes
    if(!fractional.empty())out<<fractional;
    else for(size_t i=0;i<a.selected.size();++i){if(i)out<<';';out<<a.selected[i];}
    out<<'\n';
}

int main() {
    cout<<"========== KNAPSACK PROJECT - USTHB ==========\n";
    cout<<"Enter the full path of knapsack_dataset_students: ";
    string root;getline(cin,root);
    if(root.size()>=2 && root[0]=='"' && root[root.size()-1]=='"')root=root.substr(1,root.size()-2);
    while(!root.empty() && (root[root.size()-1]==' ' || root[root.size()-1]=='\t'))root.erase(root.size()-1);
    for(size_t i=0;i<root.size();++i)if(root[i]=='\\')root[i]='/';
    if(root.empty()){cerr<<"Empty dataset path.\n";return 1;}

    // Les 15 tailles officielles : 1 000 instances attendues pour chaque taille.
    const char* folders[]={"n0010","n0020","n0030","n0050","n0075","n0100","n0150","n0250","n0400","n0650","n1000","n1600","n2500","n4000","n10000"};
    const int expectedN[]={10,20,30,50,75,100,150,250,400,650,1000,1600,2500,4000,10000};
    const size_t EXPECTED_INSTANCES_PER_SIZE=1000;
    ofstream out("knapsack_results.csv");
    if(!out){cerr<<"Cannot create knapsack_results.csv\n";return 1;}
    out<<"instance_id,family,n,capacity,algorithm,status,objective_value,time_ms,memory_bytes,selected_items\n";  // [AJOUT] memory_bytes

    size_t total=0,datasets=0;
    for(int d=0;d<15;++d) {
        string folder=root+"/knapsack_"+folders[d];vector<Instance> instances;
        cout<<"\nReading "<<folders[d]<<" ...\n";
        if(!readInstances(folder,instances)){
            cerr<<"ERROR: dataset missing or unreadable: "<<folder<<"\n";
            cerr<<"Check the folder name and its instances/items CSV files.\n";
            return 1;
        }
        if(instances.size()!=EXPECTED_INSTANCES_PER_SIZE){
            cerr<<"ERROR: "<<folders[d]<<" contains "<<instances.size()
                <<" instances; expected "<<EXPECTED_INSTANCES_PER_SIZE<<".\n";
            cerr<<"Execution stopped to avoid generating incomplete results.\n";
            return 1;
        }
        for(size_t k=0;k<instances.size();++k){
            if(instances[k].n!=expectedN[d]){
                cerr<<"ERROR: instance "<<instances[k].id<<" declares n="
                    <<instances[k].n<<" but folder "<<folders[d]
                    <<" expects n="<<expectedN[d]<<".\n";
                return 1;
            }
            if(instances[k].items.size()!=static_cast<size_t>(expectedN[d])){
                cerr<<"ERROR: instance "<<instances[k].id<<" has "
                    <<instances[k].items.size()<<" items; expected "
                    <<expectedN[d]<<".\n";
                return 1;
            }
        }
        ++datasets;cout<<instances.size()<<" validated instances loaded.\n";
        for(size_t k=0;k<instances.size();++k) {
            const Instance& x=instances[k];++total;
            Answer a1=repeatRun([&]{return solveRecursiveDFS(x);});writeRow(out,x,"RecursiveDFS",a1);
            Answer a2=repeatRun([&]{return solveIterativeDFS(x);});writeRow(out,x,"IterativeDFS",a2);
            Answer a3=repeatRun([&]{return solveBFS(x);});writeRow(out,x,"BFS",a3);
            Answer a4=repeatRun([&]{return solveTopDown(x);});writeRow(out,x,"TopDownDP",a4);
            Answer a5=repeatRun([&]{return solveBottomUp(x);});writeRow(out,x,"BottomUpDP",a5);
            Answer a6=repeatRun([&]{return solveFractional(x,1);});writeRow(out,x,"Fractional_HighestValue",a6,fractionalSelection(x,1));
            Answer a7=repeatRun([&]{return solveFractional(x,2);});writeRow(out,x,"Fractional_LowestWeight",a7,fractionalSelection(x,2));
            Answer a8=repeatRun([&]{return solveFractional(x,3);});writeRow(out,x,"Fractional_HighestRatio",a8,fractionalSelection(x,3));
            if(total%10==0)cout<<"Processed instances: "<<total<<'\r'<<flush;
        }
        out.flush();cout<<"\nFinished "<<folders[d]<<".\n";
    }
    out.close();
    cout<<"\nFinished. Datasets: "<<datasets<<"/15; instances: "<<total<<".\n";
    cout<<"Results saved in knapsack_results.csv\n";
    return 0;
}

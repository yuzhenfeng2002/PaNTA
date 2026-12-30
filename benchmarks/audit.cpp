#include <queue>
#include <unordered_map>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <random>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <numeric>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
using namespace std;
using Clock = chrono::steady_clock;
using Vec = vector<double>;
using List = vector<int>;
struct Arc {
    int u,v;
    double t0,b,cap,p;
    double x=0,t=0;
    double cost(double f) const {
        return t0*(1.+b*pow(max(0.,f)/cap,p));
    }
};
struct OD {
    int o,d;
    double q;

};
struct Net {
    int n=0,first=0;
    vector<Arc> a;
    vector<List> out;
    vector<OD> pairs;
    explicit Net(const string& file, bool through) {
        ifstream graph(file+"_net.tntp"),demand(file+"_trips.tntp");
        if (!graph||!demand) throw runtime_error("Missing network");
        string s;
        while(getline(graph,s)){
            if(s.find("<NUMBER OF NODES>")!=string::npos) n=stoi(s.substr(s.find('>')+1));
            if(s.find("<FIRST THRU NODE>")!=string::npos) first=stoi(s.substr(s.find('>')+1))-1;
            if(s.find("<END OF METADATA>")!=string::npos) break;
        }
        if(through) first=0;
        out.resize(n);
        while(getline(graph,s)){
            istringstream in(s);
            int u,v;
            double cap,len,t,alpha,p;
            if(!(in>>u>>v>>cap>>len>>t>>alpha>>p)) continue;
            if(p<0||cap<=0||t<0||alpha<0) throw runtime_error("Invalid BPR");
            out.at(u-1).push_back(a.size());
            a.push_back({u-1,v-1,t,alpha,cap,p});

        }
        int o=-1;
        while(getline(demand,s)){
            if(s.find("Origin")!=string::npos){o=stoi(s.substr(s.find("Origin")+6))-1;continue;}
            if(o<0) continue;
            istringstream in(s); int d; double q; char sep;
            while(in>>d>>sep>>q>>sep) if(q>0&&o!=d-1) pairs.push_back({o,d-1,q});
        }
        for(const auto& e:a)if(e.v<0||e.v>=n)throw runtime_error("Unknown link endpoint");
        for(const auto& w:pairs)if(w.d<0||w.d>=n||w.o<0||w.o>=n)throw runtime_error("Unknown OD node");
        if(pairs.empty())throw runtime_error("No demands");
    }
};
// Recompute the fractional FW gap using the original arcs only and fresh
// Dijkstra trees. Also check link signs, zone rules and node imbalances.
int main(int argc,char**argv){
    if(argc<3)return 1;
    Net g(argv[1],false);
    for(int i=2;i<argc;++i){
        ifstream in(argv[i]);long double total=0,sp=0,objective=0,art=0;
        int u,v;double f,neg=0;
        vector<long double> bal(g.n), zoneIn(g.first), zoneOut(g.first);
        for(auto& l:g.a){
            if(!(in>>u>>v>>f)||u!=l.u+1||v!=l.v+1||!isfinite(f))throw runtime_error("Link mismatch");
            l.x=f;l.t=l.cost(f);
            total+=(long double)f*l.t;
            objective+=(long double)f*(l.t0+(l.t-l.t0)/(l.p+1.));
            neg=min(neg,f);
            bal[u-1]+=f;bal[v-1]-=f;
            if(u<=g.first)zoneOut[u-1]+=f;
            if(v<=g.first)zoneIn[v-1]+=f;
        }
        while(in>>u>>v>>f)art+=abs(f);
        Vec d(g.n);
        using Item=pair<double,int>;
        int last=-1;
        for(auto& w:g.pairs){
            bal[w.o]-=w.q;bal[w.d]+=w.q;
            if(w.o<g.first)zoneOut[w.o]-=w.q;
            if(w.d<g.first)zoneIn[w.d]-=w.q;
            if(last!=w.o){
                last=w.o;
                fill(d.begin(),d.end(),numeric_limits<double>::infinity());
                priority_queue<Item,vector<Item>,greater<Item>> q;
                d[last]=0;q.push({0,last});
                while(!q.empty()){
                    auto [du,u]=q.top();q.pop();
                    if(du!=d[u]||(u<g.first&&u!=last))continue;
                    for(int e:g.out[u]){
                        auto& l=g.a[e];double newd=du+l.t;
                        if(newd<d[l.v]){
                            d[l.v]=newd;q.push({newd,l.v});
                        }
                    }
                }
            }
            sp+=(long double)w.q*d[w.d];
        }
        long double err=0;
        for(auto v:bal)err=max(err,abs(v));
        for(auto v:zoneIn)err=max(err,abs(v));
        for(auto v:zoneOut)err=max(err,abs(v));
        cout<<setprecision(16)<<argv[i]<<" "<<(total-sp)/total<<" "<<err<<" "<<neg<<" "<<art<<" "<<objective<<" "<<total<<" "<<g.pairs.size()<<endl;
    }
}

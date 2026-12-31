#include "../src/Actor.h"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <iostream>
#include <set>
#include <cmath>
#define CHECK(x) do{if(!(x))throw std::runtime_error("Failed: " #x);}while(0)
int main(int argc,char**argv)try{
 CHECK(argc==3);namespace fs=std::filesystem;std::ifstream in(argv[1]);CHECK(in.good());std::string line;std::set<std::string> ids;std::set<int> actors;int count=0;
 while(std::getline(in,line)){if(line.empty()||line[0]=='#')continue;std::vector<std::string> f;std::stringstream row(line);std::string v;while(std::getline(row,v,'\t'))f.push_back(v);CHECK(f.size()==9);CHECK(ids.insert(f[0]).second);CHECK(actors.insert(std::stoi(f[1])).second);
  for(int tier=7;tier<=8;++tier){Bananas3D::Actor a((fs::path(argv[2])/fs::path(f[tier])).lexically_normal().string());CHECK(a.primitives.size()==1);auto&p=a.primitives[0];CHECK(a.data->animations_count==5);CHECK(a.data->skins_count==1&&a.data->skins[0].joints_count==52);CHECK(p.morphs.size()==6);CHECK(a.Palette(p).size()==52);a.Play("Idle",0);a.Step(.15);auto mesh=a.data->nodes[p.node].mesh;CHECK(mesh->target_names_count==6);
   for(size_t j=0;j<p.morphs.size();++j){a.morph.clear();std::string n=mesh->target_names[j];size_t vertex=0;float greatest=0;for(size_t i=0;i<p.vertices.size();++i){auto d=p.morphs[j][i];float m=std::abs(d[0])+std::abs(d[1])+std::abs(d[2]);if(m>greatest){greatest=m;vertex=i;}}CHECK(greatest>.001f);auto before=a.Morphed(p,vertex);a.morph[n]=1;auto after=a.Morphed(p,vertex);float delta=0;for(int k=0;k<3;++k){CHECK(std::isfinite(after.position[k]));delta+=std::abs(after.position[k]-before.position[k]);}CHECK(delta>.001f);a.morph.clear();auto reset=a.Morphed(p,vertex);for(int k=0;k<3;++k)CHECK(std::abs(reset.position[k]-before.position[k])<.00001f);}
   std::cout<<f[0]<<' '<<(tier==7?"Game":"HD")<<" vertices="<<p.vertices.size()<<" triangles="<<p.indices.size()/3<<" six morphs + reset + animation PASS\n";++count;
  }
 }
 CHECK(ids.size()==18&&count==36);std::cout<<"KU_PRESET_NATIVE_ACTOR_36_TIERS_PASS\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}

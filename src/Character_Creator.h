#include <cstring>
#include <limits>
#include "../../../../Source/Bananas_Units.h"
// Reusable live character creator for morph-enabled humanoid assets.
// Called inside the renderer's existing ImGui frame; all widgets share normal
// SDL keyboard/mouse and gamepad navigation. No game-specific rules in the host.
struct Creator_Preset {
    std::string id,label,game,hd;
    int actorID=0,sex=0,age=28;
    float height=1.68f,weight=65.f;
};
struct Creator_Wardrobe_Style { std::string label,style; std::array<float,3> base{},accent{},trim{}; };
struct Creator_Equipment {int trade=0;std::string id,label,slot,bone,anchor,game,hd;bool minorSafe=false;};
struct Creator_State {
    std::string folder, model, error, loadedSex, tradeList;
    std::array<char,65> name{};
    int sex=0, tab=0, preset=0, trade=0, selected=-1, age=28;
    bool hd=false, manifestRead=false, dressedOriginals=false;
    Bananas_Units::Unit_System units=Bananas_Units::Unit_System::Standard;
    std::chrono::steady_clock::time_point lastUnitsRead{};
    std::vector<Creator_Preset> presets;
    float height=1.68f, weight=65.f, yaw=180.f;
    float headWidth=0, headLength=0, jaw=0, nose=0, cheeks=0, hairVolume=0, hairLength=0;
    std::array<float,3> skin{.72f,.49f,.34f}, hair{.22f,.13f,.075f}, lips{.55f,.29f,.24f}, eyes{.18f,.11f,.075f};
    std::array<float,12> lastColor{};
    std::vector<unsigned char> atlas,mask,eyeMask,wardrobeMap;
    std::map<int,Creator_Wardrobe_Style> wardrobeStyles;
    std::map<std::string,std::pair<std::string,std::string>> modularPresets; bool modularActive=false;
    std::vector<Creator_Equipment> equipment;std::string equipmentID,equipmentLoaded,equipmentStatus;
    std::string wardrobeKey,wardrobeStatus; int wardrobeW=0,wardrobeH=0,wardrobeApplied=-1; bool wardrobeRead=false, originalClothing=false;
    int textureW=0, textureH=0;
    bool textureDirty=true, keyboard=false, lower=false, closeUp=false, confirmed=false, cancelled=false, first=true;
};
static std::map<std::string,Creator_State> Creator_States;
static const std::array<std::array<float,3>,4> Creator_Skin_Presets{{
    {{.72f,.49f,.34f}},{{.78f,.59f,.39f}},{{.56f,.35f,.22f}},{{.29f,.16f,.10f}}
}};
static const char* Creator_Tabs[]={"Body","Head","Face","Hair","Trades"};
static std::string Creator_Asset(const std::string &id){return "CharacterCreator."+id;}
static std::string Creator_Canonical_Number(float v){std::ostringstream out;out<<std::setprecision(std::numeric_limits<float>::max_digits10)<<v;return out.str();}
static int Creator_Age_Group(int age){return age<=12?0:age<=17?1:age>=60?3:2;}
static void Creator_Presets_Load(Creator_State&s){
    if(s.manifestRead)return;
    s.manifestRead=true;
    std::ifstream in(fs::u8path(Normalize_Path(Mesh_Path+s.folder+"/Presets.tsv")));
    std::string line;std::set<std::string> ids;std::set<int> actorIds;
    while(std::getline(in,line)){
        if(line.empty()||line[0]=='#')continue;
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        std::vector<std::string> f;std::istringstream row(line);std::string part;while(std::getline(row,part,'\t'))f.push_back(part);
        if(f.size()!=9)continue;
        Creator_Preset p;
        try{p.id=f[0];p.actorID=std::stoi(f[1]);p.label=f[2];p.sex=f[3]=="Male"?1:0;p.age=std::stoi(f[4]);p.height=std::stof(f[5]);p.weight=std::stof(f[6]);p.game=f[7];p.hd=f[8];
            if((f[3]!="Male"&&f[3]!="Female")||p.id.empty()||p.label.empty()||p.actorID<1||p.age<5||p.age>90||!std::isfinite(p.height)||!std::isfinite(p.weight)||p.height<.8f||p.height>2.3f||p.weight<15||p.weight>150||p.game.empty()||!ids.insert(p.id).second||!actorIds.insert(p.actorID).second)continue;
            s.presets.push_back(std::move(p));}catch(const std::exception&){}
    }
}
static void Creator_Modular_Presets_Load(Creator_State&s){
    std::ifstream in(fs::u8path(Normalize_Path(Mesh_Path+s.folder+"/Modular/Approved.tsv")));
    for(std::string line;std::getline(in,line);){
        if(line.empty()||line[0]=='#')continue;
        std::istringstream row(line);std::string id,game,hd;
        if(!std::getline(row,id,'\t')||!std::getline(row,game,'\t'))continue;
        if(!std::getline(row,hd))hd.clear();
        if(!hd.empty()&&hd.back()=='\r')hd.pop_back();
        const auto prefix=s.folder+"/Modular/Exports/"+id+"_";
        if(game!=prefix+"Game_Modular.glb" || (!hd.empty()&&hd!=prefix+"HD_Modular.glb"))continue;
        auto valid=[&](const std::string&p){if(p.empty())return false;auto q=fs::u8path(Normalize_Path(Mesh_Path+p));auto mask=q;mask.replace_extension(".wardrobe");return fs::is_regular_file(q)&&fs::is_regular_file(mask);};
        if(valid(game))s.modularPresets.emplace(id,std::make_pair(game,valid(hd)?hd:std::string{}));
    }
}
static void Creator_Equipment_Load(Creator_State&s){
    std::ifstream in(fs::u8path(Normalize_Path(Mesh_Path+s.folder+"/Modular/Equipment.tsv")));
    for(std::string line;std::getline(in,line);){
        if(line.empty()||line[0]=='#')continue;
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        std::istringstream row(line);std::vector<std::string> f;for(std::string part;std::getline(row,part,'\t');)f.push_back(part);
        if(f.size()!=9)continue;
        Creator_Equipment e;
        try{e.trade=std::stoi(f[0]);e.id=f[1];e.label=f[2];e.slot=f[3];e.bone=f[4];e.anchor=f[5];e.game=f[6];e.hd=f[7];e.minorSafe=f[8]=="1";
        auto pathOK=[](const std::string&p){return p.rfind("../3D_Models/Trade_Equipment_V1/",0)==0&&p.find("..",3)==std::string::npos&&p.size()>4&&p.substr(p.size()-4)==".glb";};
        if(e.trade>0&&pathOK(e.game)&&pathOK(e.hd)&&((e.slot=="right_hand"&&e.bone=="Hand.R")||(e.slot=="left_hand"&&e.bone=="Hand.L")||((e.slot=="belt_left"||e.slot=="belt_right")&&e.bone=="Hips")||(e.slot=="back"&&e.bone=="Chest")))s.equipment.push_back(std::move(e));}
        catch(const std::exception&){}
    }
}
static const Creator_Equipment* Creator_Equipment_Current(const Creator_State&s){
    for(const auto&e:s.equipment)if(e.trade==s.trade&&e.id==s.equipmentID&&(s.age>=18||e.minorSafe))return &e;
    return nullptr;
}
static const Creator_Preset* Creator_Current(const Creator_State&s){return s.selected>=0&&size_t(s.selected)<s.presets.size()?&s.presets[size_t(s.selected)]:nullptr;}
static int Creator_Find(const Creator_State&s,int sex,int group){for(size_t i=0;i<s.presets.size();++i)if(s.presets[i].sex==sex&&Creator_Age_Group(s.presets[i].age)==group)return int(i);return -1;}
static void Creator_Reset_Shape(Creator_State&s){s.headWidth=s.headLength=s.jaw=s.nose=s.cheeks=s.hairVolume=s.hairLength=0;}
static void Creator_Select(Creator_State&s,int index,bool keepAge=false){
    s.selected=index;const int age=s.age;Creator_Reset_Shape(s);s.hd=false;s.textureDirty=true;
    if(auto p=Creator_Current(s)){s.sex=p->sex;s.age=keepAge?age:p->age;s.height=p->height;s.weight=p->weight;}
    else {s.age=keepAge?age:28;s.height=s.sex?1.8f:1.68f;s.weight=s.sex?75.f:65.f;}
}
static std::vector<unsigned char> Creator_Read_Surface(const std::string& file,int &w,int &h){
    SDL_Surface* original=IMG_Load(file.c_str());
    if(!original)throw std::runtime_error("Cannot load creator texture: "+file);
    SDL_Surface* surface=SDL_ConvertSurfaceFormat(original,SDL_PIXELFORMAT_ABGR8888,0);SDL_FreeSurface(original);
    if(!surface)throw std::runtime_error("Cannot decode creator texture");
    w=surface->w;h=surface->h;
    if(w<=0||h<=0||w>4096||h>4096){SDL_FreeSurface(surface);throw std::runtime_error("Invalid creator texture dimensions");}
    std::vector<unsigned char> data(size_t(w)*h*4);
    for(int y=0;y<h;++y)std::memcpy(data.data()+size_t(y)*w*4,static_cast<unsigned char*>(surface->pixels)+size_t(y)*surface->pitch,size_t(w)*4);
    SDL_FreeSurface(surface);return data;
}
#include "Creator_Wardrobe.h"
// Optional fully editable original pair; only select it when the complete project
// asset set is installed. Other Appeal apps retain their established V4 paths.
static std::string Creator_Original_Root(const Creator_State&s){return s.folder+(s.dressedOriginals?"/Original_Peasant":"");}
static std::string Creator_Original_Model(const Creator_State&s,bool hd){return Creator_Original_Root(s)+"/"+(s.sex?"Male":"Female")+(hd&&s.dressedOriginals?"_HD.glb":".glb");}
static bool Creator_Dressed_Originals_Ready(const Creator_State&s){
    for(const char*sex:{"Female","Male"})for(const char*tail:{".glb","_HD.glb","_Atlas.png","_Mask.png","_Eye_Mask.png"})
        if(!fs::is_regular_file(fs::u8path(Normalize_Path(Mesh_Path+s.folder+"/Original_Peasant/"+sex+tail))))return false;
    return true;
}
static void Creator_Load(const std::string&id,Creator_State &s){
    std::string sex=s.sex?"Male":"Female",asset=Creator_Asset(id);
    if(auto p=Creator_Current(s)){
        std::string model=s.hd&&!p->hd.empty()?p->hd:p->game;
        auto fitted=s.modularPresets.find(p->id);std::string modular;
        if(fitted!=s.modularPresets.end())modular=s.hd?fitted->second.second:fitted->second.first;
        if(!modular.empty())model=modular;
        if(s.loadedSex==model&&Assets.count(asset))return;
        if(!Load_Actor(asset,model))throw std::runtime_error("Unable to load selected preset");
        s.modularActive=Need_Actor(asset).wardrobe_ready;s.model=model;s.loadedSex=model;s.atlas.clear();s.mask.clear();s.eyeMask.clear();s.textureDirty=true;s.wardrobeKey=p->id;s.wardrobeApplied=-1;Play_Actor_Clip(asset,"Idle",0);return;
    }
    std::string v4key="V4_"+sex;std::string v4model=Creator_Original_Model(s,s.hd);
    auto fitted=s.modularPresets.find(v4key);if(fitted!=s.modularPresets.end())v4model=fitted->second.first;
    if(s.loadedSex==v4model && Assets.count(asset))return;
    int w,h,mw,mh,ew,eh;
    auto atlas=Creator_Read_Surface(Normalize_Path(Mesh_Path+Creator_Original_Root(s)+"/"+sex+"_Atlas.png"),w,h);
    auto mask=Creator_Read_Surface(Normalize_Path(Mesh_Path+Creator_Original_Root(s)+"/"+sex+"_Mask.png"),mw,mh);
    auto eyeMask=Creator_Read_Surface(Normalize_Path(Mesh_Path+Creator_Original_Root(s)+"/"+sex+"_Eye_Mask.png"),ew,eh);
    if(w!=mw||h!=mh||w!=ew||h!=eh)throw std::runtime_error("Creator atlas and mask sizes differ");
    s.model=v4model;
    if(!Load_Actor(asset,s.model))throw std::runtime_error("Unable to load character");
    s.modularActive=Need_Actor(asset).wardrobe_ready;s.loadedSex=v4model;s.atlas=std::move(atlas);s.mask=std::move(mask);s.eyeMask=std::move(eyeMask);s.textureW=w;s.textureH=h;s.textureDirty=true;s.wardrobeKey=v4key;s.wardrobeApplied=-1;
    Play_Actor_Clip(asset,"Idle",0);
}
#if defined(__GNUC__) && !defined(__clang__)
__attribute__((optimize("O2")))
#endif
static void Creator_Colors(const std::string&id,Creator_State&s){
    std::array<float,12> val{};
    std::copy(s.skin.begin(),s.skin.end(),val.begin());std::copy(s.hair.begin(),s.hair.end(),val.begin()+3);
    std::copy(s.lips.begin(),s.lips.end(),val.begin()+6);std::copy(s.eyes.begin(),s.eyes.end(),val.begin()+9);
    if(!s.textureDirty && val==s.lastColor)return;
    static const float base[12]={.72f,.49f,.34f,.22f,.13f,.075f,.55f,.29f,.24f,.18f,.11f,.075f};
    float ratio[12];for(int i=0;i<12;++i)ratio[i]=std::clamp(val[i]/base[i],0.f,12.f);
    std::string asset=Creator_Asset(id);
    auto data=s.atlas;
    for(size_t i=0;i<data.size();i+=4){
        float skin=s.mask[i]/255.f, hair=s.mask[i+1]/255.f, lips=s.mask[i+2]/255.f;
        float iris=s.eyeMask[i]/255.f, aperture=s.eyeMask[i+1]/255.f;
        // Keep the visible opening (sclera, pupil, iris) free from skin and
        // hair tint. Lip tint multiplies the normal complexion instead of
        // cutting a pale hole in darker skin. Only the traced iris ring tints.
        skin*=1-aperture;hair*=1-std::max(aperture,lips);
        if(skin==0 && hair==0 && lips==0 && iris==0)continue;
        for(int c=0;c<3;++c){
            float f=1+skin*(ratio[c]-1)+hair*(ratio[c+3]-1);
            f*=1+lips*(ratio[c+6]-1);f*=1+iris*(ratio[c+9]-1);
            data[i+c]=static_cast<unsigned char>(std::clamp(data[i+c]*f,0.f,255.f));
        }
    }
    auto *surface=SDL_CreateRGBSurfaceWithFormatFrom(data.data(),s.textureW,s.textureH,32,s.textureW*4,SDL_PIXELFORMAT_ABGR8888);
    if(!surface)throw std::runtime_error("Cannot make character material");
    auto tex=Create_GL_Texture_From_Surface(surface);
    if(!tex)throw std::runtime_error("Cannot upload character material");
    std::string key="Actor."+asset+".0";auto old=Textures.find(key);if(old!=Textures.end())Destroy_Texture(old->second);
    Textures[key]={"",tex,s.textureW,s.textureH};Actor_Material(asset,0,key,1,1,1);
    s.lastColor=val;s.textureDirty=false;
}
static void Creator_Morph(const std::string& asset,const char* plus,const char* minus,float v){
    Set_Actor_Morph(asset,plus,std::max(0.f,v));Set_Actor_Morph(asset,minus,std::max(0.f,-v));
}
static void Creator_Equip(const std::string&id,Creator_State&s){
    const auto parent=Creator_Asset(id),child=parent+".Equipment";const auto*e=Creator_Equipment_Current(s);
    if(!e)s.equipmentID.clear();
    std::string path=e?(s.hd?e->hd:e->game):"";
    bool attached=false;if(Assets.count(parent))for(auto&a:Assets.at(parent).Attachments)if(a.Asset==child)attached=true;
    if(e&&s.equipmentLoaded==path&&attached)return;
    if(attached)Detach_Actor(parent,child);
    if(Assets.count(child))Free_Asset(child);
    s.equipmentLoaded.clear();s.equipmentStatus.clear();
    if(!e)return;
    try{
       if(!Load_Actor(child,path))throw std::runtime_error("Unable to load equipment");
       float ratio=(Creator_Current(s)?Creator_Current(s)->height:(s.sex?1.8f:1.68f))/1.79f;
       float x=0,y=0,z=0,qx=0,qy=0,qz=0,qw=1;
       if(e->slot=="right_hand"||e->slot=="left_hand"){y=.053f*ratio;qx=.70710678f;qw=.70710678f;}
       else if(e->slot=="belt_left"||e->slot=="belt_right"){x=(e->slot=="belt_left"?.145f:-.145f)*ratio*(s.weight>75?1.10f:1.f);y=.095f*ratio;z=.03f*ratio;}
       else if(e->slot=="back"){y=.09f*ratio;z=-.13f*ratio;}
       if(!Attach_Actor_At_Socket(parent,child,e->bone,e->anchor,x,y,z,qx,qy,qz,qw))throw std::runtime_error("Unable to align equipment socket");
       s.equipmentLoaded=path;s.equipmentStatus=e->label;
    }catch(const std::exception&){if(Assets.count(child))Free_Asset(child);s.equipmentStatus="Equipment preview unavailable";}
}
static void Creator_Apply(const std::string&id,Creator_State &s,Window_State &window){
    Creator_Load(id,s);auto p=Creator_Current(s);if(!p)Creator_Colors(id,s);auto a=Creator_Asset(id);
    auto&actor=Need_Actor(a);auto style=s.wardrobeStyles.find(s.trade);
    if(!s.originalClothing&&s.modularActive&&actor.Set_Wardrobe(s.trade)){s.wardrobeApplied=s.trade;s.wardrobeStatus=(style==s.wardrobeStyles.end()?"Selected trade":style->second.label)+" modular outfit";}
    else{s.wardrobeApplied=0;s.wardrobeStatus=s.originalClothing?"Original outfit retained. Trade choice changes your profession, not clothing.":"Neutral original clothing retained: validated modular fit unavailable.";}
    float baseHeight=p?p->height:(s.sex?(s.dressedOriginals?1.79f:1.8f):1.68f);
    float kg=p?p->weight:(s.sex?75.f:65.f);
    float width=std::clamp((s.weight-kg)/(p?std::max(12.f,kg*.45f):(s.weight>=kg?55.f:30.f)),-1.f,1.f);
    Creator_Morph(a,"Build_Larger","Build_Slimmer",width);
    Creator_Morph(a,"Head_Wider","Head_Narrower",s.headWidth);
    Creator_Morph(a,"Head_Longer","Head_Shorter",s.headLength);
    if(!p){
    Creator_Morph(a,"Jaw_Wider","Jaw_Narrower",s.jaw);
    Creator_Morph(a,"Nose_Pronounced","Nose_Subtle",s.nose);
    Creator_Morph(a,"Cheeks_Fuller","Cheeks_Slimmer",s.cheeks);
    Creator_Morph(a,"Hair_Fuller","Hair_Flatter",s.hairVolume);
    Creator_Morph(a,"Hair_Longer","Hair_Shorter",s.hairLength);
    }
    float scale=s.height/baseHeight;
    float halfY=s.closeUp?std::max(.25f,s.height*.20f):1.15f;
    float halfX=halfY*float(window.Width)/std::max(1,window.Height);
    Set_Ortho("Main",-halfX,halfX,-halfY,halfY,-10,10);
    Set_Camera_Location("Main",0,s.closeUp?s.height-.16f:s.height*.5f,0);
    Set_Location(a,halfX*.53f,0,0);Set_Orientation(a,s.yaw,0,0);Set_Scale(a,scale,scale,scale);
    Step_Actor(a,std::clamp(double(ImGui::GetIO().DeltaTime),0.,.10));Creator_Equip(id,s);
}
static void Creator_Read_Units(Creator_State&s){
    const auto now=std::chrono::steady_clock::now();
    if(now-s.lastUnitsRead<std::chrono::milliseconds(500))return;
    s.units=Bananas_Units::Read();s.lastUnitsRead=now;
}
static void Creator_Measurements(Creator_State&s,float minH,float maxH,float minWeight,float maxWeight){
    // Conversion is display-only. No rounding of the original SI values occurs unless a slider changes.
    if(s.units==Bananas_Units::Unit_System::Standard){
        int inches=Bananas_Units::Meters_To_Inches(s.height);
        const auto display=Bananas_Units::Feet_Inches(inches);
        if(ImGui::SliderInt("Height (ft/in)",&inches,Bananas_Units::Meters_To_Inches(minH),Bananas_Units::Meters_To_Inches(maxH),display.c_str(),ImGuiSliderFlags_NoInput))
            s.height=std::clamp(float(Bananas_Units::Inches_To_Meters(inches)),minH,maxH);
        int pounds=Bananas_Units::Kg_To_Pounds(s.weight);
        if(ImGui::SliderInt("Weight (lb)",&pounds,Bananas_Units::Kg_To_Pounds(minWeight),Bananas_Units::Kg_To_Pounds(maxWeight),"%d",ImGuiSliderFlags_NoInput))
            s.weight=std::clamp(float(Bananas_Units::Pounds_To_Kg(pounds)),minWeight,maxWeight);
    }else{
        ImGui::SliderFloat("Height (m)",&s.height,minH,maxH,"%.2f");
        ImGui::SliderFloat("Weight (kg)",&s.weight,minWeight,maxWeight,"%.0f");
    }
}
static void Creator_Color_Picker(const char*label,std::array<float,3>&color){
    ImGui::PushID(label);
    ImGui::TextUnformatted(label);
    ImGui::SetNextItemWidth(std::min(190.f,ImGui::GetContentRegionAvail().x));
    ImGui::ColorPicker3("##wheel",color.data(),ImGuiColorEditFlags_PickerHueWheel|ImGuiColorEditFlags_NoInputs|ImGuiColorEditFlags_NoSidePreview|ImGuiColorEditFlags_NoSmallPreview);
    // Explicit navigable channel sliders provide a controller/keyboard equivalent
    // to dragging the hue wheel and saturation triangle.
    ImGui::SliderFloat("Red", &color[0],0,1,"%.2f");
    ImGui::SliderFloat("Green",&color[1],0,1,"%.2f");
    ImGui::SliderFloat("Blue",&color[2],0,1,"%.2f");
    ImGui::PopID();
}
static void Creator_Name_Keyboard(Creator_State&s){
    if(ImGui::Button(s.keyboard?"Hide on-screen keyboard":"On-screen keyboard"))s.keyboard=!s.keyboard;
    if(!s.keyboard)return;
    ImGui::PushID("NameKeyboard");
    const char* letters=s.lower?"abcdefghijklmnopqrstuvwxyz":"ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    for(int i=0;i<26;++i){
        char label[2]={letters[i],0};if(ImGui::Button(label,ImVec2(30,28))){auto n=std::strlen(s.name.data());if(n+1<s.name.size()){s.name[n]=letters[i];s.name[n+1]=0;}}
        if(i%7!=6 && i!=25)ImGui::SameLine();
    }
    if(ImGui::Button("Space")){auto n=std::strlen(s.name.data());if(n+1<s.name.size()){s.name[n]=' ';s.name[n+1]=0;}}
    ImGui::SameLine();if(ImGui::Button("Delete")){auto n=std::strlen(s.name.data());if(n){--n;while(n&&(static_cast<unsigned char>(s.name[n])&0xc0)==0x80)--n;s.name[n]=0;}}
    ImGui::SameLine();if(ImGui::Button("Shift"))s.lower=!s.lower;
    ImGui::SameLine();if(ImGui::Button("Done"))s.keyboard=false;
    ImGui::PopID();
}
static std::vector<std::pair<int,std::string>> Creator_Trades(const std::string&list){
    // newline-delimited positive ID and label, with negative IDs reserved.
    std::vector<std::pair<int,std::string>> rows;std::istringstream in(list);std::string line;
    while(std::getline(in,line,'|')){std::istringstream row(line);int id=0;if(row>>id){std::string name;std::getline(row>>std::ws,name);if(id&&!name.empty())rows.emplace_back(id,name);}}
    return rows;
}
void Draw_Character_Creator(const std::string&id,const std::string&folder,const std::string&tradeList,Window_State &window){
    auto &s=Creator_States[id];
    if(s.folder!=folder){
        s=Creator_State{};s.folder=folder;
        std::ifstream gender(fs::u8path(Normalize_Path(Mesh_Path+s.folder+"/Default_Gender.txt")));
        std::string initial;gender>>initial;
        if(initial=="Male"){s.sex=1;s.height=1.8f;s.weight=75.f;}
    }
    s.tradeList=tradeList;Creator_Presets_Load(s);Creator_Read_Units(s);if(!s.wardrobeRead){std::ifstream clothing(fs::u8path(Normalize_Path(Mesh_Path+s.folder+"/Clothing_Policy.txt")));std::string policy;clothing>>policy;s.originalClothing=policy=="Original";s.dressedOriginals=s.originalClothing&&Creator_Dressed_Originals_Ready(s);
        if(!s.originalClothing){s.wardrobeStyles=Creator_Wardrobe_Styles(s.folder);Creator_Modular_Presets_Load(s);}Creator_Equipment_Load(s);s.wardrobeRead=true;}
    auto trades=Creator_Trades(tradeList);
    if(s.trade==0){for(auto&t:trades)if(t.first>0){s.trade=t.first;break;}}
    auto *view=ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(view->WorkPos,ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(view->WorkSize.x*.51f,view->WorkSize.y),ImGuiCond_Always);
    if(s.first){ImGui::SetNextWindowFocus();s.first=false;}
    ImGui::PushStyleColor(ImGuiCol_WindowBg,ImVec4(.082f,.095f,.108f,1));
    ImGui::PushStyleColor(ImGuiCol_Header,ImVec4(.38f,.28f,.12f,1));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered,ImVec4(.55f,.40f,.18f,1));
    ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(.31f,.24f,.12f,1));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,ImVec4(.55f,.40f,.18f,1));
    ImGui::PushStyleColor(ImGuiCol_CheckMark,ImVec4(.95f,.75f,.32f,1));
    ImGui::PushStyleColor(ImGuiCol_FrameBg,ImVec4(.17f,.19f,.21f,1));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered,ImVec4(.30f,.28f,.22f,1));
    ImGui::PushStyleColor(ImGuiCol_SliderGrab,ImVec4(.68f,.52f,.25f,1));
    ImGui::PushStyleColor(ImGuiCol_SliderGrabActive,ImVec4(.93f,.73f,.35f,1));
    ImGui::PushStyleColor(ImGuiCol_Tab,ImVec4(.19f,.20f,.21f,1));
    ImGui::PushStyleColor(ImGuiCol_TabSelected,ImVec4(.40f,.30f,.14f,1));
    ImGui::PushStyleColor(ImGuiCol_TabHovered,ImVec4(.55f,.40f,.18f,1));
    ImGui::Begin(("Create your character###"+id).c_str(),nullptr,ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoCollapse|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoDocking);
    ImGui::SetWindowFontScale(std::clamp(view->WorkSize.y/690.f,1.f,1.35f));
    ImGui::TextColored(ImVec4(.95f,.76f,.35f,1),"CHARACTER CREATION");
    ImGui::TextWrapped("Mouse or keyboard | D-pad / left stick: navigate | shoulders: tabs | confirm button: select");
    ImGui::Separator();
    int select=-1;
    if(ImGui::IsKeyPressed(ImGuiKey_GamepadL1,false))select=(s.tab+4)%5;
    if(ImGui::IsKeyPressed(ImGuiKey_GamepadR1,false))select=(s.tab+1)%5;
    if(ImGui::BeginTabBar("CreatorTabs")){
        for(int t=0;t<5;++t){
            if(!ImGui::BeginTabItem(Creator_Tabs[t],nullptr,select==t?ImGuiTabItemFlags_SetSelected:0))continue;
            if(s.tab!=t){s.tab=t;s.closeUp=(t>=1&&t<=3);}
            ImGui::BeginChild("Controls",ImVec2(0,std::max(120.f,ImGui::GetContentRegionAvail().y-130.f)),ImGuiChildFlags_None);
            if(t==0){
                ImGui::TextUnformatted("Gender");
                int old=s.sex;ImGui::RadioButton("Female",&s.sex,0);ImGui::SameLine();ImGui::RadioButton("Male",&s.sex,1);
                if(old!=s.sex){if(Creator_Current(s))Creator_Select(s,Creator_Find(s,s.sex,Creator_Age_Group(s.age)),true);else{s.height=s.sex?1.8f:1.68f;s.weight=s.sex?75.f:65.f;}}
                if(!s.presets.empty()){
                    const auto *p=Creator_Current(s);
                    const char* originalLabel=s.dressedOriginals?(s.sex?"Original Male":"Original Female"):"Original (editable V4)";const char* label=p?p->label.c_str():originalLabel;
                    if(ImGui::BeginCombo("Avatar preset",label)){
                        if(ImGui::Selectable(originalLabel,!p))Creator_Select(s,-1);
                        for(size_t i=0;i<s.presets.size();++i){const auto&r=s.presets[i];if(r.sex!=s.sex)continue;ImGui::PushID(r.id.c_str());if(ImGui::Selectable(r.label.c_str(),s.selected==int(i)))Creator_Select(s,int(i));if(s.selected==int(i))ImGui::SetItemDefaultFocus();ImGui::PopID();}
                        ImGui::EndCombo();
                    }
                    int oldAge=s.age;
                    if(ImGui::SliderInt("Age (years)",&s.age,9,85)&&Creator_Age_Group(oldAge)!=Creator_Age_Group(s.age))Creator_Select(s,Creator_Find(s,s.sex,Creator_Age_Group(s.age)),true);
                    ImGui::TextWrapped("Age changes the representative body class; ages inside a class keep its selected mesh.");
                    if(Creator_Current(s)||s.dressedOriginals){
                        if(ImGui::Button("Reset to preset")){int i=s.selected;Creator_Select(s,i);if(!Creator_Current(s)&&s.dressedOriginals){s.preset=0;s.skin=Creator_Skin_Presets[0];s.hair={.22f,.13f,.075f};s.lips={.55f,.29f,.24f};s.eyes={.18f,.11f,.075f};s.textureDirty=true;}}
#ifndef __ANDROID__
                        ImGui::SameLine();ImGui::Checkbox("High detail (HD)",&s.hd);
#endif
                    }
                }
                ImGui::InputText("Character name",s.name.data(),s.name.size());Creator_Name_Keyboard(s);
                if(!Creator_Current(s)){
                const char* labels[]={"Original","Golden light","Warm tan","Deep brown"};
                if(ImGui::SliderInt("Skin preset",&s.preset,0,3,labels[s.preset]))s.skin=Creator_Skin_Presets[s.preset];
                Creator_Color_Picker("Skin tone",s.skin);
                }else ImGui::TextWrapped("Original complexion preserved.");
                if(auto p=Creator_Current(s)){
                    int group=Creator_Age_Group(p->age);float minH=group==0?1.0f:group==1?1.25f:1.40f,maxH=group==0?1.55f:group==1?1.95f:2.05f;
                    Creator_Measurements(s,minH,maxH,group==0?18.f:group==1?35.f:45.f,group==0?50.f:group==1?100.f:130.f);
                }else Creator_Measurements(s,1.45f,2.05f,45.f,130.f);
            }else if(t==1){
                ImGui::SliderFloat("Head width",&s.headWidth,-1,1,"%.2f");
                ImGui::SliderFloat("Head length",&s.headLength,-1,1,"%.2f");
                if(!Creator_Current(s))Creator_Color_Picker("Complexion",s.skin);else ImGui::TextWrapped("Preset complexion is preserved; height, build and whole-head shape remain editable.");
            }else if(t==2){
                if(Creator_Current(s))ImGui::TextWrapped("This preset keeps its original facial features and colors. Individual jaw, nose, cheek, lip and iris masks need per-model calibration. Whole-head shape is editable on Head.");
                ImGui::BeginDisabled(Creator_Current(s)!=nullptr);
                ImGui::SliderFloat("Jaw width",&s.jaw,-1,1,"%.2f");
                ImGui::SliderFloat("Nose shape",&s.nose,-1,1,"%.2f");
                ImGui::SliderFloat("Cheek shape",&s.cheeks,-1,1,"%.2f");
                if(ImGui::BeginTable("FaceColors",2,ImGuiTableFlags_SizingStretchSame)){
                    ImGui::TableNextColumn();Creator_Color_Picker("Lip color",s.lips);
                    ImGui::TableNextColumn();Creator_Color_Picker("Eye color",s.eyes);
                    ImGui::EndTable();
                }
                ImGui::EndDisabled();
            }else if(t==3){
                if(Creator_Current(s))ImGui::TextWrapped("Original hairstyle and color are preserved; individual hair controls need per-model calibration.");
                ImGui::BeginDisabled(Creator_Current(s)!=nullptr);
                ImGui::SliderFloat("Hair volume",&s.hairVolume,-1,1,"%.2f");
                ImGui::SliderFloat("Hair length",&s.hairLength,-1,1,"%.2f");
                Creator_Color_Picker("Hair color",s.hair);
                ImGui::TextWrapped("The current hairstyle can be reshaped; future hairstyles can be added as separate assets.");
                ImGui::EndDisabled();
            }else{
                ImGui::TextUnformatted("Choose your starting trade");
                if(s.originalClothing)ImGui::TextWrapped("Choose a trade for your story and skills. Your original outfit stays the same.");
                else if(!s.wardrobeStyles.empty())ImGui::TextWrapped("Your avatar keeps its identity and body settings; each trade equips separate clothing.");
                for(const auto&trade:trades){
                    if(trade.first<0)ImGui::BeginDisabled();
                    ImGui::RadioButton(trade.second.c_str(),&s.trade,trade.first);
                    if(trade.first<0)ImGui::EndDisabled();
                }
                if(!s.wardrobeStatus.empty())ImGui::TextWrapped("%s",s.wardrobeStatus.c_str());
                if(!s.equipment.empty()){
                    const auto*e=Creator_Equipment_Current(s);
                    if(ImGui::BeginCombo("Equipment preview",e?e->label.c_str():"None")){
                        if(ImGui::Selectable("None",!e))s.equipmentID.clear();
                        for(const auto&item:s.equipment)if(item.trade==s.trade&&(s.age>=18||item.minorSafe)){
                            ImGui::PushID(item.id.c_str());if(ImGui::Selectable(item.label.c_str(),s.equipmentID==item.id))s.equipmentID=item.id;ImGui::PopID();
                        }
                        ImGui::EndCombo();
                    }
                    if(!s.equipmentStatus.empty())ImGui::TextWrapped("%s",s.equipmentStatus.c_str());
                }

            }
            ImGui::EndChild();ImGui::EndTabItem();
        }ImGui::EndTabBar();
    }
    ImGui::Separator();ImGui::Checkbox("Close-up preview",&s.closeUp);
    ImGui::SliderFloat("Rotate avatar",&s.yaw,0,360,"%.0f degrees");
    if(!s.error.empty())ImGui::TextWrapped("%s",s.error.c_str());
    bool named=std::string(s.name.data()).find_first_not_of(" \t\r\n")!=std::string::npos;
    bool validTrade=std::any_of(trades.begin(),trades.end(),[&](auto&t){return t.first>0&&t.first==s.trade;});
    if(!named||!validTrade||!s.error.empty())ImGui::BeginDisabled();
    if(ImGui::Button("Create character",ImVec2(150,32)))s.confirmed=true;
    if(!named||!validTrade||!s.error.empty())ImGui::EndDisabled();
    ImGui::SameLine();if(ImGui::Button("Cancel",ImVec2(90,32)))s.cancelled=true;
    try {Creator_Apply(id,s,window);s.error.clear();}catch(const std::exception&e){s.error=e.what();s.confirmed=false;}
    ImGui::End();ImGui::PopStyleColor(13);
}
extern "C" void GUI_Character_Creator(std::string id,std::string folder,std::string tradeList){
    GUI_Command c;c.Kind="Character_Creator";c.Name=id;c.Value_Text=folder;c.Extra_Text=tradeList;GUI_Commands.push_back(std::move(c));
}
extern "C" std::string Character_Creator_Info(std::string id,std::string field){
    auto it=Creator_States.find(id);if(it==Creator_States.end())return field=="Confirmed"||field=="Cancelled"?"0":"";
    auto &s=it->second;
    if(field=="Preset")return Creator_Current(s)?Creator_Current(s)->id:(s.sex?"V4_Male":"V4_Female");
    if(field=="Actor_ID")return std::to_string(Creator_Current(s)?Creator_Current(s)->actorID:(s.sex?5:1));
    if(field=="Age")return std::to_string(s.age);
    if(field=="Detail")return s.hd?"HD":"Game";
    if(field=="Preset_Count")return std::to_string(s.presets.size());
    if(field=="Name")return s.name.data();
    if(field=="Gender")return s.sex?"Male":"Female";
    if(field=="Model")return s.model;
    if(field=="Model_Game"||field=="Model_HD"){
        auto*p=Creator_Current(s);auto key=p?p->id:(s.sex?"V4_Male":"V4_Female");
        auto found=s.modularPresets.find(key);if(found!=s.modularPresets.end()){auto path=field=="Model_Game"?found->second.first:found->second.second;if(!path.empty())return path;}
        return p?(field=="Model_Game"?p->game:p->hd):(s.dressedOriginals?Creator_Original_Model(s,field=="Model_HD"):s.model);
    }
    if(field=="Trade")return std::to_string(s.trade);
    if(field=="Wardrobe")return s.wardrobeStatus;
    if(field=="Wardrobe_Key")return s.wardrobeKey;
    if(field=="Wardrobe_Applied")return std::to_string(s.wardrobeApplied);
    if(field=="Wardrobe_Modular")return (!s.originalClothing&&s.modularActive)?"1":"0";
    if(field=="Equipment_ID")return s.equipmentLoaded.empty()?"":s.equipmentID;
    if(field=="Equipment_Status")return s.equipmentStatus;
    if(field=="Wardrobe_Meshes"){if(!Assets.count(Creator_Asset(id)))return "0";auto&actor=Need_Actor(Creator_Asset(id));int n=0;for(auto&p:actor.primitives)if(p.wardrobe_group==actor.wardrobe_selected&&p.wardrobe_group)n++;return std::to_string(n);}
    if(field=="Confirmed")return s.confirmed?"1":"0";
    if(field=="Cancelled")return s.cancelled?"1":"0";
    if(field=="Measurement_Units")return Bananas_Units::Name(s.units);
    if(field=="Height_Display")return s.units==Bananas_Units::Unit_System::Standard?Bananas_Units::Feet_Inches(Bananas_Units::Meters_To_Inches(s.height)):std::to_string(s.height)+" m";
    if(field=="Weight_Display")return s.units==Bananas_Units::Unit_System::Standard?std::to_string(Bananas_Units::Kg_To_Pounds(s.weight))+" lb":std::to_string(s.weight)+" kg";
    if(field=="Height")return Creator_Canonical_Number(s.height);
    if(field=="Weight")return Creator_Canonical_Number(s.weight);
    if(field=="Error")return s.error;
    if(field=="Tab")return std::to_string(s.tab);
    if(field=="Lip_Color"||field=="Eye_Color"){
        const auto &c=field=="Lip_Color"?s.lips:s.eyes;
        return std::to_string(c[0])+" "+std::to_string(c[1])+" "+std::to_string(c[2]);
    }
    if(field=="Appearance"){std::ostringstream out;if(auto p=Creator_Current(s)){out<<std::setprecision(std::numeric_limits<float>::max_digits10)<<"KU_CREATOR_3 "<<p->id<<' '<<s.age<<' '<<(s.hd?"HD":"Game")<<' '<<s.sex<<' '<<s.height<<' '<<s.weight<<' '<<s.headWidth<<' '<<s.headLength;return out.str();}out<<"KU_CREATOR_2 "<<s.sex<<' '<<Creator_Canonical_Number(s.height)<<' '<<Creator_Canonical_Number(s.weight)<<' '<<s.headWidth<<' '<<s.headLength<<' '<<s.jaw<<' '<<s.nose<<' '<<s.cheeks<<' '<<s.hairVolume<<' '<<s.hairLength;for(auto c:s.skin)out<<' '<<c;for(auto c:s.hair)out<<' '<<c;for(auto c:s.lips)out<<' '<<c;for(auto c:s.eyes)out<<' '<<c;return out.str();}
    return "";
}
extern "C" void Character_Creator_Close(std::string id,int reset){
    auto it=Creator_States.find(id);if(reset){Free_Asset(Creator_Asset(id)+".Equipment");Free_Asset(Creator_Asset(id));if(it!=Creator_States.end())Creator_States.erase(it);}else if(it!=Creator_States.end()){it->second.confirmed=false;it->second.cancelled=false;it->second.first=true;}
}



// Keep the exact customized avatar, rather than an old portrait, on the
// post-confirmation origin screen. The game can rotate it in four directions.
extern "C" void Character_Creator_Preview(std::string id,int direction){
    auto it=Creator_States.find(id);auto*window=Render_Window();if(it==Creator_States.end()||!window)return;
    auto &s=it->second;
    bool old=s.closeUp;s.closeUp=false;Creator_Apply(id,s,*window);s.closeUp=old;
    float halfY=s.height*1.25f;float halfX=halfY*float(window->Width)/std::max(1,window->Height);
    Set_Ortho("Main",-halfX,halfX,-halfY,halfY,-10,10);
    Set_Camera_Location("Main",0,s.height*.5f,0);
    Set_Location(Creator_Asset(id),0,0,0);
    Set_Orientation(Creator_Asset(id),180.f+90.f*direction,0,0);
}

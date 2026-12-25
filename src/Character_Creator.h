#include <cstring>
// Reusable live character creator for morph-enabled humanoid assets.
// Called inside the renderer's existing ImGui frame; all widgets share normal
// SDL keyboard/mouse and gamepad navigation. No game-specific rules in the host.
struct Creator_State {
    std::string folder, model, error, loadedSex, tradeList;
    std::array<char,65> name{};
    int sex=0, tab=0, preset=0, trade=0;
    float height=1.68f, weight=65.f, yaw=180.f;
    float headWidth=0, headLength=0, jaw=0, nose=0, cheeks=0, hairVolume=0, hairLength=0;
    std::array<float,3> skin{.72f,.49f,.34f}, hair{.22f,.13f,.075f}, lips{.55f,.29f,.24f}, eyes{.18f,.11f,.075f};
    std::array<float,12> lastColor{};
    std::vector<unsigned char> atlas,mask,eyeMask;
    int textureW=0, textureH=0;
    bool textureDirty=true, keyboard=false, lower=false, closeUp=false, confirmed=false, cancelled=false, first=true;
};
static std::map<std::string,Creator_State> Creator_States;
static const std::array<std::array<float,3>,4> Creator_Skin_Presets{{
    {{.72f,.49f,.34f}},{{.78f,.59f,.39f}},{{.56f,.35f,.22f}},{{.29f,.16f,.10f}}
}};
static const char* Creator_Tabs[]={"Body","Head","Face","Hair","Trades"};
static std::string Creator_Asset(const std::string &id){return "CharacterCreator."+id;}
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
static void Creator_Load(const std::string&id,Creator_State &s){
    std::string sex=s.sex?"Male":"Female",asset=Creator_Asset(id);
    if(s.loadedSex==sex && Assets.count(asset))return;
    int w,h,mw,mh,ew,eh;
    auto atlas=Creator_Read_Surface(Normalize_Path(Mesh_Path+s.folder+"/"+sex+"_Atlas.png"),w,h);
    auto mask=Creator_Read_Surface(Normalize_Path(Mesh_Path+s.folder+"/"+sex+"_Mask.png"),mw,mh);
    auto eyeMask=Creator_Read_Surface(Normalize_Path(Mesh_Path+s.folder+"/"+sex+"_Eye_Mask.png"),ew,eh);
    if(w!=mw||h!=mh||w!=ew||h!=eh)throw std::runtime_error("Creator atlas and mask sizes differ");
    s.model=s.folder+"/"+sex+".glb";
    if(!Load_Actor(asset,s.model))throw std::runtime_error("Unable to load character");
    s.loadedSex=sex;s.atlas=std::move(atlas);s.mask=std::move(mask);s.eyeMask=std::move(eyeMask);s.textureW=w;s.textureH=h;s.textureDirty=true;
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
static void Creator_Apply(const std::string&id,Creator_State &s,Window_State &window){
    Creator_Load(id,s);Creator_Colors(id,s);auto a=Creator_Asset(id);

    float baseHeight=s.sex?1.8f:1.68f;
    float kg=s.sex?75.f:65.f;
    float width=std::clamp((s.weight-kg)/(s.weight>=kg?55.f:30.f),-1.f,1.f);
    Creator_Morph(a,"Build_Larger","Build_Slimmer",width);
    Creator_Morph(a,"Head_Wider","Head_Narrower",s.headWidth);
    Creator_Morph(a,"Head_Longer","Head_Shorter",s.headLength);
    Creator_Morph(a,"Jaw_Wider","Jaw_Narrower",s.jaw);
    Creator_Morph(a,"Nose_Pronounced","Nose_Subtle",s.nose);
    Creator_Morph(a,"Cheeks_Fuller","Cheeks_Slimmer",s.cheeks);
    Creator_Morph(a,"Hair_Fuller","Hair_Flatter",s.hairVolume);
    Creator_Morph(a,"Hair_Longer","Hair_Shorter",s.hairLength);
    float scale=s.height/baseHeight;
    float halfY=s.closeUp?.34f:1.15f;
    float halfX=halfY*float(window.Width)/std::max(1,window.Height);
    Set_Ortho("Main",-halfX,halfX,-halfY,halfY,-10,10);
    Set_Camera_Location("Main",0,s.closeUp?s.height-.16f:s.height*.5f,0);
    Set_Location(a,halfX*.53f,0,0);Set_Orientation(a,s.yaw,0,0);Set_Scale(a,scale,scale,scale);
    Step_Actor(a,std::clamp(double(ImGui::GetIO().DeltaTime),0.,.10));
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
    if(s.folder!=folder){s=Creator_State{};s.folder=folder;}
    s.tradeList=tradeList;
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
                if(old!=s.sex){s.height=s.sex?1.8f:1.68f;s.weight=s.sex?75.f:65.f;}
                ImGui::InputText("Character name",s.name.data(),s.name.size());Creator_Name_Keyboard(s);
                const char* labels[]={"Original","Golden light","Warm tan","Deep brown"};
                if(ImGui::SliderInt("Skin preset",&s.preset,0,3,labels[s.preset]))s.skin=Creator_Skin_Presets[s.preset];
                Creator_Color_Picker("Skin tone",s.skin);
                ImGui::SliderFloat("Height (m)",&s.height,1.45f,2.05f,"%.2f");
                ImGui::SliderFloat("Weight (kg)",&s.weight,45.f,130.f,"%.0f");
            }else if(t==1){
                ImGui::SliderFloat("Head width",&s.headWidth,-1,1,"%.2f");
                ImGui::SliderFloat("Head length",&s.headLength,-1,1,"%.2f");
                Creator_Color_Picker("Complexion",s.skin);
            }else if(t==2){
                ImGui::SliderFloat("Jaw width",&s.jaw,-1,1,"%.2f");
                ImGui::SliderFloat("Nose shape",&s.nose,-1,1,"%.2f");
                ImGui::SliderFloat("Cheek shape",&s.cheeks,-1,1,"%.2f");
                if(ImGui::BeginTable("FaceColors",2,ImGuiTableFlags_SizingStretchSame)){
                    ImGui::TableNextColumn();Creator_Color_Picker("Lip color",s.lips);
                    ImGui::TableNextColumn();Creator_Color_Picker("Eye color",s.eyes);
                    ImGui::EndTable();
                }
            }else if(t==3){
                ImGui::SliderFloat("Hair volume",&s.hairVolume,-1,1,"%.2f");
                ImGui::SliderFloat("Hair length",&s.hairLength,-1,1,"%.2f");
                Creator_Color_Picker("Hair color",s.hair);
                ImGui::TextWrapped("The current hairstyle can be reshaped; future hairstyles can be added as separate assets.");
            }else{
                ImGui::TextUnformatted("Choose your starting trade");
                for(const auto&trade:trades){
                    if(trade.first<0)ImGui::BeginDisabled();
                    ImGui::RadioButton(trade.second.c_str(),&s.trade,trade.first);
                    if(trade.first<0)ImGui::EndDisabled();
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
    if(field=="Name")return s.name.data();
    if(field=="Gender")return s.sex?"Male":"Female";
    if(field=="Model")return s.model;
    if(field=="Trade")return std::to_string(s.trade);
    if(field=="Confirmed")return s.confirmed?"1":"0";
    if(field=="Cancelled")return s.cancelled?"1":"0";
    if(field=="Height")return std::to_string(s.height);
    if(field=="Weight")return std::to_string(s.weight);
    if(field=="Error")return s.error;
    if(field=="Tab")return std::to_string(s.tab);
    if(field=="Lip_Color"||field=="Eye_Color"){
        const auto &c=field=="Lip_Color"?s.lips:s.eyes;
        return std::to_string(c[0])+" "+std::to_string(c[1])+" "+std::to_string(c[2]);
    }
    if(field=="Appearance"){std::ostringstream out;out<<"KU_CREATOR_2 "<<s.sex<<' '<<s.height<<' '<<s.weight<<' '<<s.headWidth<<' '<<s.headLength<<' '<<s.jaw<<' '<<s.nose<<' '<<s.cheeks<<' '<<s.hairVolume<<' '<<s.hairLength;for(auto c:s.skin)out<<' '<<c;for(auto c:s.hair)out<<' '<<c;for(auto c:s.lips)out<<' '<<c;for(auto c:s.eyes)out<<' '<<c;return out.str();}
    return "";
}
extern "C" void Character_Creator_Close(std::string id,int reset){
    auto it=Creator_States.find(id);if(reset){Free_Asset(Creator_Asset(id));if(it!=Creator_States.end())Creator_States.erase(it);}else if(it!=Creator_States.end()){it->second.confirmed=false;it->second.cancelled=false;it->second.first=true;}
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

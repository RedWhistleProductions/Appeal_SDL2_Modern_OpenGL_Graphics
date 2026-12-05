#pragma once
// Entries: stable integer ID, label, sprite-root file, frame W/H, frame, span (TSV).
inline void Draw_Tile_Palette(const GUI_Command &C, Viewport_Input &Input)
{
    struct Tile { int id=0,w=0,h=0,frame=0,span=1,rx=0,ry=0,rw=0,rh=0; std::string name,file; };
    std::vector<Tile> tiles; std::istringstream stream(C.Value_Text); std::string line;
    while(tiles.size()<65536 && std::getline(stream,line)) {
        std::istringstream row(line);std::string field;std::vector<std::string> f;
        while(std::getline(row,field,'\t'))f.push_back(field);
        if(f.size()!=7 && f.size()!=11)continue;
        try { Tile t; t.id=std::stoi(f[0]);t.name=f[1];t.file=f[2];t.w=std::stoi(f[3]);t.h=std::stoi(f[4]);t.frame=std::stoi(f[5]);t.span=std::stoi(f[6]);
            if(f.size()==11){t.rx=std::stoi(f[7]);t.ry=std::stoi(f[8]);t.rw=std::stoi(f[9]);t.rh=std::stoi(f[10]);if(t.rx<0||t.ry<0||t.rw<=0||t.rh<=0)continue;}
            if(t.id>=0 && t.w>0 && t.h>0 && t.frame>=0 && t.span>0)tiles.push_back(t);
        } catch(const std::exception&) {}
    }
    const bool sheet=C.Value!=0;
    if(sheet)std::stable_sort(tiles.begin(),tiles.end(),[](const Tile &a,const Tile &b){
        if(a.file!=b.file)return a.file<b.file;
        if(a.w!=b.w)return a.w<b.w;
        if(a.h!=b.h)return a.h<b.h;
        return a.frame<b.frame;
    });
    ImGui::PushID(C.Name.c_str());
    ImGui::BeginChild("Tiles",ImVec2(0,0),false,ImGuiWindowFlags_HorizontalScrollbar);
    Input=Viewport_Input{};ImVec2 start=ImGui::GetCursorScreenPos(),padding=ImGui::GetCursorPos();
    Input.Origin_X=int(start.x);Input.Origin_Y=int(start.y);
    Input.Width=int(ImGui::GetContentRegionAvail().x);Input.Height=int(ImGui::GetContentRegionAvail().y);
    float size=float(std::clamp(C.Image_Size,24,128)),step=size+8;
    const int columns=std::max(1,int(ImGui::GetContentRegionAvail().x/step));
    auto texture=[&](const Tile &t)->Texture_State* {
        std::string file=Normalize_Path(Graphics_Path+"Sprites/"+t.file),key="Animation:"+file;
        auto found=Textures.find(key);
        if(found==Textures.end()) {Texture_State image;image.File=file;image.Texture=Load_GL_Texture_File(file,&image.Width,&image.Height);
            if(!image.Texture)return nullptr;
            found=Textures.emplace(key,std::move(image)).first;}
        return &found->second;
    };
    auto thumbnail=[&](const Tile &t,Texture_State *image,ImVec2 p,float width,float height) {
        auto *draw=ImGui::GetWindowDrawList();
        for(int y=0;y<int(height);y+=8)for(int x=0;x<int(width);x+=8)
            draw->AddRectFilled(ImVec2(p.x+x,p.y+y),ImVec2(p.x+std::min(float(x+8),width),p.y+std::min(float(y+8),height)),
                ((x/8+y/8)%2)?IM_COL32(90,94,102,255):IM_COL32(145,149,157,255));
        if(!image || t.w>image->Width || t.h>image->Height)return;
        int cols=image->Width/t.w,col=t.frame%cols,row=t.frame/cols;
        if(row>=image->Height/t.h || t.span>cols-col)return;
        int sx=col*t.w,sy=row*t.h,sw=t.w*t.span,sh=t.h;
        if(t.rw>0) {sx=t.rx;sy=t.ry;sw=t.rw;sh=t.rh;}
        if(sx<0||sy<0||sw>image->Width-sx||sh>image->Height-sy)return;
        float ratio=float(sw)/sh,iw=width,ih=iw/ratio;if(ih>height){ih=height;iw=ih*ratio;}
        ImVec2 a(p.x+(width-iw)*.5f,p.y+(height-ih)*.5f),b(a.x+iw,a.y+ih);
        draw->AddImage(static_cast<ImTextureID>(image->Texture),a,b,
            ImVec2(float(sx)/image->Width,float(sy)/image->Height),
            ImVec2(float(sx+sw)/image->Width,float(sy+sh)/image->Height));
    };
    std::string group;float groupY=0,bottom=0,maxWidth=0;int packed=0;
    for(const auto &t:tiles) {
        auto *image=texture(t);float x=0,y=0,width=size,height=size;
        if(sheet) {
            std::string key=t.file+"\t"+std::to_string(t.w)+"x"+std::to_string(t.h);
            if(key!=group) {
                group=key;ImGui::SetCursorPos(ImVec2(padding.x,padding.y+bottom));ImGui::TextUnformatted(t.file.c_str());
                groupY=ImGui::GetCursorPosY()-padding.y;bottom=groupY;
            }
            int cols=image?std::max(1,image->Width/t.w):1;
            if(t.frame/cols>4096)continue; // Ignore malformed/unbounded catalog frames.
            x=float(t.frame%cols)*step;y=groupY+float(t.frame/cols)*step;
            width=size*std::min(t.span,cols-t.frame%cols)+8*(std::min(t.span,cols-t.frame%cols)-1);
        } else {x=float(packed%columns)*step;y=float(packed/columns)*step;++packed;}
        ImGui::SetCursorPos(ImVec2(padding.x+x,padding.y+y));ImGui::PushID(t.id);
        ImGui::InvisibleButton("Tile",ImVec2(width,height),ImGuiButtonFlags_MouseButtonLeft|ImGuiButtonFlags_MouseButtonRight);
        bool hover=ImGui::IsItemHovered();ImVec2 p=ImGui::GetItemRectMin();
        if(hover){Input.Hovered=1;Input.X=t.id;Input.Left=ImGui::IsMouseClicked(0);Input.Right=ImGui::IsMouseClicked(1);}
        if(ImGui::IsItemVisible()) {
            thumbnail(t,image,p,width,height);auto *draw=ImGui::GetWindowDrawList();
            bool left=t.name==C.Text,right=t.name==C.Extra_Text;
            draw->AddRect(p,ImVec2(p.x+width,p.y+height),left?IM_COL32(60,210,255,255):right?IM_COL32(255,180,60,255):IM_COL32(65,70,80,255),0,0,left||right?3:1);
            if(left||right){const char *label=left?(right?"L/R":"L"):"R";draw->AddRectFilled(p,ImVec2(p.x+25,p.y+16),IM_COL32(20,25,30,230));draw->AddText(p,IM_COL32(255,255,255,255),label);}
            if(hover)draw->AddRect(p,ImVec2(p.x+width,p.y+height),IM_COL32(255,255,255,255),0,0,2);
        }
        if(hover) {
            ImGui::BeginTooltip();ImGui::TextUnformatted(t.name.c_str());ImGui::TextUnformatted(t.file.c_str());
            if(t.rw>0)ImGui::Text("Stamp %d x %d cells | %d x %d pixels",t.rw/64,t.rh/64,t.rw,t.rh);
            else ImGui::Text("Frame %d | %d x %d pixels",t.frame,t.w*t.span,t.h);
            auto p=ImGui::GetCursorScreenPos();thumbnail(t,image,p,128,128);ImGui::Dummy(ImVec2(128,128));
            ImGui::TextUnformatted("Left click: left brush   Right click: right brush");ImGui::EndTooltip();
        }
        ImGui::PopID();bottom=std::max(bottom,y+step);maxWidth=std::max(maxWidth,x+width);
    }
    if(tiles.empty())ImGui::TextUnformatted("No matching tiles. Adjust the search, sheet or layer filters.");
    else {ImGui::SetCursorPos(ImVec2(padding.x+maxWidth,padding.y+bottom));ImGui::Dummy(ImVec2(1,1));}
    ImGui::EndChild();ImGui::PopID();
}

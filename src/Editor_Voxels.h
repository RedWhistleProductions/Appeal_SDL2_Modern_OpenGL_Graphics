#pragma once
// Shared perspective voxel viewport for both SDL2 OpenGL GUI backends.
inline void Draw_Editor_Voxels(const GUI_Command &C,Viewport_Input &Input)
{
    struct V { float x,y,z; V operator+(V b)const{return{x+b.x,y+b.y,z+b.z};} V operator-(V b)const{return{x-b.x,y-b.y,z-b.z};} V operator*(float s)const{return{x*s,y*s,z*s};} };
    auto dot=[](V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;};
    auto cross=[](V a,V b)->V{return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};};
    auto norm=[&](V a){return a*(1.0f/std::sqrt(std::max(0.00001f,dot(a,a))));};
    ImVec2 Origin=ImGui::GetCursorScreenPos(),Avail=ImGui::GetContentRegionAvail();
    ImVec2 Size(std::max(1.0f,Avail.x),std::max(1.0f,Avail.y)),End(Origin.x+Size.x,Origin.y+Size.y);
    ImGui::PushID(C.Name.c_str());ImGui::InvisibleButton("Volume",Size,ImGuiButtonFlags_MouseButtonLeft|ImGuiButtonFlags_MouseButtonRight|ImGuiButtonFlags_MouseButtonMiddle);
    Input=Viewport_Input{};Input.Origin_X=int(Origin.x);Input.Origin_Y=int(Origin.y);Input.Width=int(Size.x);Input.Height=int(Size.y);
    bool Hover=ImGui::IsItemHovered();auto &IO=ImGui::GetIO();
    Input.Yaw=C.Image_Y;Input.Pitch=C.Image_W;
    if(Hover&&IO.KeyAlt&&ImGui::IsMouseDragging(ImGuiMouseButton_Left)){
        Input.Orbit=1;
        Input.Yaw=int(C.Image_Y+IO.MouseDelta.x);Input.Pitch=std::clamp(int(C.Image_W-IO.MouseDelta.y),10,85);
    }
    Input.Yaw=((Input.Yaw+180)%360+360)%360-180;
    const float pi=3.14159265358979323846f;
    float yaw=Input.Yaw*pi/180,pitch=Input.Pitch*pi/180;
    float extent=float(std::max({C.Min,C.Max,C.Value,1}));
    V target{C.Min*.5f,C.Value*.35f,C.Max*.5f};
    float distance=extent*std::clamp(C.Image_H/100.0f,1.0f,8.0f);
    V eye=target+V{std::sin(yaw)*std::cos(pitch),std::sin(pitch),std::cos(yaw)*std::cos(pitch)}*distance;
    V forward=norm(target-eye),right=norm(cross(forward,{0,1,0})),up=cross(right,forward);
    float focal=Size.y*.9f;
    auto project=[&](V p,ImVec2 &out){V q=p-eye;float z=dot(q,forward);if(z<=.05f)return false;out={Origin.x+Size.x*.5f+dot(q,right)*focal/z,Origin.y+Size.y*.5f-dot(q,up)*focal/z};return true;};
    if(Hover){
        Input.Wheel=int(IO.MouseWheel);Input.Hovered=1;
        V ray=forward+right*((IO.MousePos.x-Origin.x-Size.x*.5f)/focal)+up*((Origin.y+Size.y*.5f-IO.MousePos.y)/focal);
        if(std::abs(ray.y)>.00001f){float t=(C.Image_X-eye.y)/ray.y;V hit=eye+ray*t;
            if(t>0 && hit.x>=0&&hit.z>=0&&hit.x<C.Min&&hit.z<C.Max){
                Input.X=int(std::floor(hit.x));Input.Y=C.Image_X;Input.Z=int(std::floor(hit.z));
                if(!IO.KeyAlt){Input.Left=ImGui::IsMouseDown(0);Input.Right=ImGui::IsMouseDown(1);Input.Middle=ImGui::IsMouseDown(2);}
            }
        }
    }
    auto *Draw=ImGui::GetWindowDrawList();Draw->PushClipRect(Origin,End,true);Draw->AddRectFilled(Origin,End,IM_COL32(24,28,36,255));
    struct Face { V p[4];float depth;ImU32 color; };
    std::vector<Face> faces;std::istringstream data(C.Value_Text);std::string record;int count=0;
    const int indices[6][4]={{0,3,2,1},{4,5,6,7},{0,4,7,3},{1,2,6,5},{0,1,5,4},{3,7,6,2}};
    V normals[6]={{0,0,-1},{0,0,1},{-1,0,0},{1,0,0},{0,-1,0},{0,1,0}};
    while(std::getline(data,record,';')&&count<4096){
        std::replace(record.begin(),record.end(),',',' ');std::istringstream row(record);float x,y,z,w,h,d;int r,g,b;
        if(!(row>>x>>y>>z>>w>>h>>d>>r>>g>>b)||w<=0||h<=0||d<=0) { continue; }
        ++count;
        V vertices[8]={{x,y,z},{x+w,y,z},{x+w,y+h,z},{x,y+h,z},{x,y,z+d},{x+w,y,z+d},{x+w,y+h,z+d},{x,y+h,z+d}};
        for(int f=0;f<6;++f){V center{};Face face{};for(int j=0;j<4;++j){face.p[j]=vertices[indices[f][j]];center=center+face.p[j]*.25f;}
            if(dot(normals[f],eye-center)<=0)continue;
            face.depth=dot(center-eye,forward);float light=f==5?1.0f:(f==2||f==3?.73f:.88f);
            face.color=IM_COL32(int(std::clamp(r,0,255)*light),int(std::clamp(g,0,255)*light),int(std::clamp(b,0,255)*light),255);faces.push_back(face);
        }
    }
    std::sort(faces.begin(),faces.end(),[](const Face&a,const Face&b){return a.depth>b.depth;});
    ImDrawListFlags old=Draw->Flags;Draw->Flags&=~ImDrawListFlags_AntiAliasedFill;
    for(const auto &face:faces){ImVec2 points[4];bool valid=true;for(int j=0;j<4;++j)valid=project(face.p[j],points[j])&&valid;if(valid)Draw->AddConvexPolyFilled(points,4,face.color);}
    Draw->Flags=old;
    auto line=[&](V a,V b,ImU32 color,float width=1.0f){ImVec2 p,q;if(project(a,p)&&project(b,q))Draw->AddLine(p,q,color,width);};
    // The active horizontal edit plane remains visible through occupied cells.
    int step=std::max(1,std::max(C.Min,C.Max)/64);
    for(int x=0;x<=C.Min;x+=step)line({float(x),float(C.Image_X),0},{float(x),float(C.Image_X),float(C.Max)},IM_COL32(110,140,170,90));
    for(int z=0;z<=C.Max;z+=step)line({0,float(C.Image_X),float(z)},{float(C.Min),float(C.Image_X),float(z)},IM_COL32(110,140,170,90));
    line({0,0,0},{2,0,0},IM_COL32(255,90,90,255),3);line({0,0,0},{0,2,0},IM_COL32(90,255,90,255),3);line({0,0,0},{0,0,2},IM_COL32(90,150,255,255),3);
    if(Input.X>=0){float x=float(Input.X),y=float(Input.Y)+.015f,z=float(Input.Z);ImU32 color=IM_COL32(255,215,70,255);line({x,y,z},{x+1,y,z},color,2);line({x+1,y,z},{x+1,y,z+1},color,2);line({x+1,y,z+1},{x,y,z+1},color,2);line({x,y,z+1},{x,y,z},color,2);}
    Draw->PopClipRect();ImGui::PopID();
}

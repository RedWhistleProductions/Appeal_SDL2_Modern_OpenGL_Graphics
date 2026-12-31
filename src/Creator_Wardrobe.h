static std::map<int,Creator_Wardrobe_Style> Creator_Wardrobe_Styles(const std::string&folder){
    std::map<int,Creator_Wardrobe_Style> rows;
    std::ifstream in(fs::u8path(Normalize_Path(Mesh_Path+folder+"/Wardrobe/Trades.tsv")));
    for(std::string line;std::getline(in,line);){
        if(line.empty()||line[0]=='#')continue;
        std::istringstream s(line);int id=0;Creator_Wardrobe_Style a;
        if(s>>id>>a.label>>a.style>>a.base[0]>>a.base[1]>>a.base[2]>>a.accent[0]>>a.accent[1]>>a.accent[2]>>a.trim[0]>>a.trim[1]>>a.trim[2]&&id>0)
            rows.emplace(id,std::move(a));
    }
    return rows;
}

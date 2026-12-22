#pragma once
#include <cstdint>
#include <cstddef>
#include <iterator>
namespace pad {
struct Key { int code;const char* name;const char* upper=nullptr;float span=1; };
enum { Shift=-2, Ctrl=-1, Option=-4, Cmd=-8, Hide=-15, ToggleIME=-16, ToTop=-17 };
constexpr Key numbers[]={
    {41,"Esc"},{53,"`","~"},{30,"1","!"},{31,"2","@"},{32,"3","#"},{33,"4","$"},
    {34,"5","%"},{35,"6","^"},{36,"7","&"},{37,"8","*"},{38,"9","("},{39,"0",")"},
    {45,"-","_"},{46,"=","+"},{42,"⌫",nullptr,1.5f}
};
constexpr Key rowQ[]={
    {43,"Tab",nullptr,1.5f},{20,"q","Q"},{26,"w","W"},{8,"e","E"},{21,"r","R"},{23,"t","T"},
    {28,"y","Y"},{24,"u","U"},{12,"i","I"},{18,"o","O"},{19,"p","P"},{47,"[","{"},{48,"]","}"},{49,"\\","|"}
};
constexpr Key rowA[]={
    {Shift,"⇧",nullptr,1.7f},{4,"a","A"},{22,"s","S"},{7,"d","D"},{9,"f","F"},{10,"g","G"},
    {11,"h","H"},{13,"j","J"},{14,"k","K"},{15,"l","L"},{51,";",":"},{52,"'","\""},{40,"回车",nullptr,2.1f}
};
constexpr Key rowZ[]={
    {Ctrl,"Ctrl",nullptr,1.45f},{29,"z","Z"},{27,"x","X"},{6,"c","C"},{25,"v","V"},{5,"b","B"},
    {17,"n","N"},{16,"m","M"},{54,",","<"},{55,".",">"},{56,"/","?"},{82,"↑"},{Hide,"收起",nullptr,1.7f}
};
constexpr Key bottom[]={
    {ToggleIME,"中 / 英",nullptr,1.8f},{Option,"⌥",nullptr,1.15f},{Cmd,"⌘",nullptr,1.35f},
    {44,"空格",nullptr,5},{80,"←"},{81,"↓"},{79,"→"},{ToTop,"移至顶部","移至底部",1.95f}
};
struct Row {const Key *keys;size_t count;};
constexpr Row rows[]={{numbers,std::size(numbers)},{rowQ,std::size(rowQ)},{rowA,std::size(rowA)},
                      {rowZ,std::size(rowZ)},{bottom,std::size(bottom)}};
}

// Original, asset-free fixtures for the game's shared presentation paths.
#include <cassert>
#include <cmath>
#include <cstring>
#include "render_ios.cpp"

gx::Batch::~Batch()=default;
void fatal(const char*,...){std::abort();}
namespace {
bool near(float a,float b,float e=1e-4f){return std::fabs(a-b)<e;}
gx::PixelState state(){
 gx::PixelState s{};s.proj[6]=1;s.proj[0]=2.f/640;s.proj[1]=-1;s.proj[2]=-2.f/480;s.proj[3]=1;
 s.viewport[0]=320;s.viewport[1]=-240;s.viewport[3]=1004;s.viewport[4]=924;
 s.bp[0x59]=342|(342<<10);s.bp[0x20]=684|(684<<12);s.bp[0x21]=1163|(1323<<12);
 s.tex_id[0]=1;s.bp[0x28]=0x40;s.num_texgens=1;s.bp[0x88]=(5u<<20)|91|(115<<10);return s;
}
gx::Cmd quad(gx::Batch& b,gx::PixelState s,float x,float y,float w,float h){
 gx::Cmd c{};c.type=gx::CmdType::Draw;c.vcount=c.count=4;c.vfirst=b.verts.size();c.state=b.states.size();b.states.push_back(s);
 for(unsigned i=0;i<4;++i){gx::GpuVertex v;memset(&v,0,sizeof v);v.pos[0]=x+((i&1)?w:0);v.pos[1]=y+((i&2)?h:0);v.tex[0][0]=(i&1)?1:0;v.tex[0][1]=(i&2)?1:0;v.tex[0][2]=1;v.col[0][3]=255;b.verts.push_back(v);}
 b.cmds.push_back(c);return c;
}
unsigned world_cell(gx::Batch& b,float x,float y,float w,float h){
 auto c=state();c.proj[6]=0;c.proj[0]=1;c.proj[1]=0;c.proj[2]=(4.f/3)*(w/640)/(h/480);c.proj[3]=0;
 c.viewport[0]=w*.5f;c.viewport[1]=-h*.5f;c.viewport[3]=684+x+w*.5f;c.viewport[4]=684+y+h*.5f;
 c.bp[0x20]=unsigned(684+y)|(unsigned(684+x)<<12);c.bp[0x21]=unsigned(684+y+h-1)|(unsigned(684+x+w-1)<<12);
 unsigned draw=b.cmds.size();auto cmd=quad(b,c,-1,-1,2,2);for(unsigned i=0;i<12;++i)b.verts.push_back(b.verts[cmd.vfirst+i%4]);
 for(unsigned i=0;i<16;++i)b.verts[cmd.vfirst+i].pos[2]=-5;
 b.cmds[draw].vcount=16;b.cmds[draw].count=24;return draw;
}


}
int main(){
    constexpr int width=2868,height=1320;
    // Different authored canvases/native families must all pass through intact.
    gx::Batch ui;
    for(unsigned tag:{0u,0x80u,0x40u,0xc0u}){
        auto s=state();s.tag=tag;quad(ui,s,68,57,92,116);
    }
    auto commands=ui.cmds;auto states=ui.states;auto vertices=ui.verts;
    for(auto mode:{ios_scene::Mode::World,ios_scene::Mode::Menu,ios_scene::Mode::Flat,ios_scene::Mode::Movie}){
        gx::g_ios_scene.store(mode);gx::ios_widen(ui,width,height);
        assert(ui.states.size()==states.size());
        for(unsigned i=0;i<commands.size();++i)assert(ui.cmds[i].state==commands[i].state);
        assert(!std::memcmp(ui.states.data(),states.data(),states.size()*sizeof(gx::PixelState)));
        assert(!std::memcmp(ui.verts.data(),vertices.data(),vertices.size()*sizeof(gx::GpuVertex)));
    }
    // World camera expands its horizontal field of view; adjacent HUD is untouched.
    gx::Batch world;const unsigned camera=world_cell(world,0,0,640,480);
    quad(world,state(),68,57,92,116);
    const auto hud=world.states[world.cmds.back().state];
    gx::g_ios_scene.store(ios_scene::Mode::World);gx::ios_widen(world,width,height);
    const auto& adjusted=world.states[world.cmds[camera].state];
    assert(near(std::fabs(adjusted.proj[2]/adjusted.proj[0]),float(width)/height));
    assert(!std::memcmp(&world.states[world.cmds.back().state],&hud,sizeof hud));
    // Menu cameras preserve the game's finite authored framing.
    gx::Batch menu;world_cell(menu,0,0,640,480);auto before=menu.states[0];
    gx::g_ios_scene.store(ios_scene::Mode::Menu);gx::ios_widen(menu,width,height);
    assert(menu.states.size()==1 && !std::memcmp(&menu.states[0],&before,sizeof before));
    puts("Raw 2D fixtures passed: original UI retained, world cameras expanded");
}

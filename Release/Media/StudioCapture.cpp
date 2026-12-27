#include "App/EditorApp.h"
#include "App/UiTheme.h"
#include "Core/UnityInstall.h"
#include "imgui.h"
#include "ImGuizmo.h"
#include "imgui_impl_dx11.h"
#include "imgui_internal.h"
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace LunaFlow;
namespace fs=std::filesystem;

// Use actual editor frames. Deterministic inputs and a 30 Hz clock keep captures
// reproducible on a physical GPU or on the Windows software rasterizer.
namespace LunaFlow {
struct EditorAppTestAccess {
    static void scene(EditorApp& e,const fs::path& project){
        e.OpenProject(project);
        if(e.error_||e.model_.skeleton.bones.size()!=19)throw std::runtime_error(e.status_);
        e.handleVisible_=false;e.settings_.showFps=false;
    }
    static void pose(EditorApp& e,int clip,double t,float yaw,float distance,float y=1.115f){
        e.SetReview(false);
        e.FinishCheck(false);
        e.PickClip(clip);e.options_.skeleton=false;e.options_.weights=false;
        e.playing_=false;e.SetTime(t);e.handleVisible_=false;
        e.camera_.target={-.03f,y,0};e.camera_.pitch=.093f;e.camera_.yaw=yaw;e.camera_.distance=distance;
    }
    static void hand(EditorApp& e){
        e.SelectJoint(12);e.tool_=EditorApp::Tool::Move;e.options_.skeleton=true;
    }
    static void wave(EditorApp& e,float t){
        auto& a=e.camera_;
        a.yaw=.36f-.41f*t;
    }
    static void move(EditorApp& e,float x,float y,bool begin){
        if(begin)e.RememberEdit();
        const auto i=e.selectedBone_;
        const auto parent=XMLoadFloat4x4(&e.pose_.global.at(e.model_.skeleton.bones.at(i).parent));
        e.edit_=TranslateInWorld(e.pose_.local.at(i),parent,{x,y,0});
        e.CommitViewportPose(parent);
    }
    static void rig(EditorApp& e){
        e.PreviewCheck(RigCheck::Arms,0,e.T("팔 올리기","Arm raise"));e.check_.playing=false;
        e.handleVisible_=false;e.options_.weights=true;e.options_.skeleton=true;
    }
    static void fx(EditorApp& e){
        e.SelectTarget(EditorApp::Target::Effect);e.SelectEffect(0);e.handleVisible_=false;
    }
    static void rigTime(EditorApp& e,int i){e.SeekDisplay(PlaybackDuration(e.check_.clip)*i/59.);}
    static void time(EditorApp& e,double t){e.SeekDisplay(t);}
    static void yaw(EditorApp& e,float value){e.camera_.yaw=value;}
    static void hide(EditorApp& e,bool hidden){e.showChat_=!hidden;}
    static void preview(EditorApp& e){e.SetReview(true);e.review_.playing=false;}
    static void guide(EditorApp& e,const fs::path& unity){
        e.SetReview(false);
        if(!unity.empty()){
            const auto state=InspectUnityProject(unity);e.unityRoot_=unity;
            e.unityInstalled_=state!=UnityImporter::Missing;e.unityDeclared_=state==UnityImporter::Declared;
        }
        e.showUnityGuide_=true;
    }
    static void connections(EditorApp& e,bool mcp){e.OpenConnections(mcp);}
    static void local(EditorApp& e){
        e.OpenConnections(false);
        e.draft_.provider=ProviderId::Ollama;e.draft_.port=Provider(e.draft_.provider).port;
        e.draft_.model[0]=0;
    }
    static void start(EditorApp& e){e.LoadDefaultCharacter();}
    static void undo(EditorApp& e){e.Undo();}
    static void assistant(EditorApp& e){
        e.mcp_.Enable();
        auto args=Json{{"summary",e.T("손 흔들기 동작을 짧게 복제하고 미리 봅니다.","Make a quicker copy of this wave and preview it.")},{"sceneToken",e.SceneToken()},
            {"steps",Json::array({
                {{"operation","duplicate_motion"},{"resultRef","shortWave"},{"arguments",{{"name",e.T("짧은 인사","Short wave")}}}},
                {{"operation","retime_motion"},{"targetRef","shortWave"},{"arguments",{{"duration",1.5}}}},
                {{"operation","preview_motion"},{"targetRef","shortWave"},{"arguments",{{"play",true}}}}})}};
        e.McpTool({{"name","lunaflow_edit"},{"arguments",args}});
    }
};
}
namespace {
void require(bool ok,const char* error){if(!ok)throw std::runtime_error(error);}
using A=EditorAppTestAccess;
constexpr UINT W=1920,H=1080;
struct Capture {
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<ID3D11Texture2D> target,staging;
    ComPtr<ID3D11RenderTargetView> view;
    fs::path folder;
    std::ofstream video;
    int frameCount=0;
    Capture(const fs::path& out,float dpi):folder(out){
        fs::create_directories(out);
        auto status=D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context);
        if(FAILED(status))status=D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context);
        require(SUCCEEDED(status),"Create DX11 device");
        ImGui::CreateContext();auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.DisplaySize={float(W),float(H)};io.DeltaTime=1.f/30;
        ConfigureUiTheme(dpi);
        LoadUiFonts(AgentExecutable().parent_path()/"Fonts");
        require(ImGui_ImplDX11_Init(device.Get(),context.Get()),"Create ImGui renderer");
        D3D11_TEXTURE2D_DESC d{};d.Width=W;d.Height=H;d.MipLevels=d.ArraySize=d.SampleDesc.Count=1;
        d.Format=DXGI_FORMAT_R8G8B8A8_UNORM;d.BindFlags=D3D11_BIND_RENDER_TARGET;
        require(SUCCEEDED(device->CreateTexture2D(&d,nullptr,&target)),"Create frame");
        require(SUCCEEDED(device->CreateRenderTargetView(target.Get(),nullptr,&view)),"Create target view");
        d.Usage=D3D11_USAGE_STAGING;d.CPUAccessFlags=D3D11_CPU_ACCESS_READ;d.BindFlags=0;
        require(SUCCEEDED(device->CreateTexture2D(&d,nullptr,&staging)),"Create readback");
    }
    ~Capture(){ImGui_ImplDX11_Shutdown();ImGui::DestroyContext();}
    void tick(EditorApp& e,bool capture=false){
        auto& io=ImGui::GetIO();
        ImGui_ImplDX11_NewFrame();ImGui::NewFrame();ImGuizmo::BeginFrame();
        e.Frame(io.DeltaTime);ImGui::Render();
        auto* rtv=view.Get();context->OMSetRenderTargets(1,&rtv,nullptr);
        const float clear[]={.043f,.051f,.075f,1};
        context->ClearRenderTargetView(rtv,clear);ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        context->OMSetRenderTargets(0,nullptr,nullptr);
        if(capture){read(video);++frameCount;}
    }
    void read(std::ostream& out){
        context->CopyResource(staging.Get(),target.Get());D3D11_MAPPED_SUBRESOURCE map{};
        require(SUCCEEDED(context->Map(staging.Get(),0,D3D11_MAP_READ,0,&map)),"Map frame");
        for(UINT y=0;y<H;++y)out.write(static_cast<const char*>(map.pData)+size_t(y)*map.RowPitch,W*4);
        context->Unmap(staging.Get(),0);require(out.good(),"Write frame");
    }
    void photo(EditorApp& e,const std::string& label){
        for(int i=0;i<5;++i)tick(e);
        std::ofstream still(folder/(label+".rgba"),std::ios::binary);read(still);
        std::cout<<label<<std::endl;
    }
    void escape(EditorApp& e){
        auto& io=ImGui::GetIO();
        io.AddKeyEvent(ImGuiKey_Escape,true);tick(e);
        io.AddKeyEvent(ImGuiKey_Escape,false);tick(e);tick(e);
    }
    void run(bool film,bool demo,bool korean,const fs::path& unity){
        const auto base=AgentExecutable().parent_path();
        EditorApp e(nullptr,device.Get(),context.Get(),base/"Shaders",folder/"capture-preferences.json",demo);
        if(korean){e.SetLanguage(true);A::start(e);}
        photo(e,"00-first-run");
        A::scene(e,base/"LunaFlow-Unity"/"Samples~"/"AnimatedSample"/"Courier.lunaflow");
        A::pose(e,0,.03,.32f,3.61f);photo(e,"01-motion");
        if(film){
            video.open(folder/"editor.rgba",std::ios::binary);
            for(int i=0;i<96;++i){A::wave(e,i/95.f);A::time(e,i/30.);tick(e,true);}
        }
        A::pose(e,0,.08,.027f,3.72f);A::rig(e);A::time(e,.81);photo(e,"02-rig");
        if(film)for(int i=0;i<60;++i){A::rigTime(e,i);tick(e,true);}
        A::pose(e,3,.63,-.21f,3.46f);A::hand(e);photo(e,"03-pose");
        for(int i=0;i<66;++i){
            const float u=i/65.f;
            const float dx=-.0013f*std::cos(u*XM_PI),dy=.0087f*std::sin(u*XM_PI);
            A::move(e,dx,dy,i==0);
            if(film)tick(e,true);
        }
        photo(e,"04-ik");A::undo(e);
        A::scene(e,base/"LunaFlow-Unity"/"Samples~"/"AnimatedSample"/"Courier.lunaflow");
        A::pose(e,2,.90f,-1.05f,4.04f,1.337f);A::fx(e);photo(e,"05-effects");
        if(film)for(int i=0;i<72;++i){A::time(e,i/30.);A::yaw(e,-1.15f+.54f*i/71);tick(e,true);}
        A::pose(e,1,.23,.81f,3.6f);A::preview(e);photo(e,"06-preview");
        if(film)for(int i=0;i<72;++i){A::time(e,std::fmod(i/30.,1.2));A::yaw(e,1.15f-.93f*i/71);tick(e,true);}
        A::pose(e,0,0,.23f,3.64f);A::guide(e,unity);photo(e,"07-unity");
        escape(e);A::connections(e,false);photo(e,"08-model");escape(e);
        A::local(e);photo(e,"12-local");escape(e);
        A::connections(e,true);photo(e,"09-external");escape(e);
        e.SetLanguage(true);photo(e,"10-korean");
        e.SetLanguage(korean);
        if(!demo){
            A::assistant(e);photo(e,"11-review");
        }
        if(film)std::cout<<"Frames "<<frameCount<<std::endl;
    }
};
}
int wmain(int argc,wchar_t** argv){
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    try{
        if(argc<3)throw std::runtime_error("Pass output folder, images/film/demo and optional scratch Unity project.");
        Capture capture(argv[1],1.25f);
        const std::wstring mode=argv[2];
        capture.run(mode==L"film"||mode==L"film-ko",mode==L"demo"||mode==L"demo-ko",mode.find(L"-ko")!=std::wstring::npos,
                    argc>3?fs::path(argv[3]):fs::path{});
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
    CoUninitialize();return 0;
}

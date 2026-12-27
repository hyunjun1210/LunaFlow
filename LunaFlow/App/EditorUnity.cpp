#include "App/EditorApp.h"
#include "App/UiKit.h"
#include "Core/UnityInstall.h"
#include <shobjidl.h>
#include <wrl/client.h>
#include <algorithm>

namespace LunaFlow {
namespace fs=std::filesystem;
void EditorApp::PickUnityProject(){
    Microsoft::WRL::ComPtr<IFileOpenDialog> dialog;
    if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog))))
        throw std::runtime_error("Cannot open the Windows folder picker.");
    dialog->SetOptions(FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST|FOS_NOCHANGEDIR);
    dialog->SetTitle(settings_.korean?L"Unity 6 프로젝트 폴더 선택":L"Choose a Unity 6 project folder");
    const HRESULT shown=dialog->Show(window_);
    ReleaseDialogInput();
    if(shown==HRESULT_FROM_WIN32(ERROR_CANCELLED))return;
    Microsoft::WRL::ComPtr<IShellItem> folder;
    PWSTR value=nullptr;
    if(FAILED(shown)||FAILED(dialog->GetResult(&folder))||FAILED(folder->GetDisplayName(SIGDN_FILESYSPATH,&value)))
        throw std::runtime_error("Cannot open the selected folder.");
    auto path=fs::path(value);CoTaskMemFree(value);
    unityRoot_.clear();unityNotice_.clear();unityInstalled_=unityDeclared_=false;
    if(path.filename()==L"Assets"||path.filename()==L"Packages")path=path.parent_path();
    const auto state=InspectUnityProject(path);
    unityRoot_=std::move(path);
    unityInstalled_=state!=UnityImporter::Missing;
    unityDeclared_=state==UnityImporter::Declared;
}

void EditorApp::UnityGuide(){
    constexpr auto popup="Unity###UnityGuide";
    if(showUnityGuide_){ImGui::OpenPopup(popup);showUnityGuide_=false;unityNotice_.clear();unityProblem_=false;}
    if(!ImGui::IsPopupOpen(popup))return;
    const auto* view=ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(view->GetCenter(),ImGuiCond_Appearing,{.5f,.5f});
    ImGui::SetNextWindowSizeConstraints({std::min(view->WorkSize.x*.94f,UiScale(548)),0},
                                        {std::min(view->WorkSize.x*.94f,UiScale(548)),view->WorkSize.y*.94f});
    bool open=true;
    if(!ImGui::BeginPopupModal(T("Unity 6로 보내기###UnityGuide","Send to Unity 6###UnityGuide"),&open,
              ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_AlwaysAutoResize))return;
    const auto package=AgentExecutable().parent_path()/L"LunaFlow-Unity";
    auto perform=[this](auto action){
        unityProblem_=false;unityNotice_.clear();
        try{action();}
        catch(const std::exception& e){unityProblem_=true;unityNotice_=e.what();}
    };
    const auto instruction=[](const char* text){
        ImGui::PushStyleColor(ImGuiCol_Text,UI::Quiet);ImGui::TextWrapped("%s",text);ImGui::PopStyleColor();
    };
    ImGui::SeparatorText(T("1   프로젝트 연결","1   Choose a project"));
    instruction(T("Assets, Packages, ProjectSettings가 있는 폴더를 선택하세요.",
                  "Choose the folder containing Assets, Packages and ProjectSettings."));
    ImGui::Spacing();
    if(UI::IconButton("##choose",UI::Icon::Open,T("Unity 6 프로젝트 폴더 선택","Choose a Unity 6 project folder"),false,
            unityRoot_.empty()?T("폴더 선택…","Choose folder…"):T("폴더 변경…","Change folder…"),
            UiScale(176),unityRoot_.empty()?UI::Button::Accent:UI::Button::Surface))perform([this]{PickUnityProject();});
    if(!unityRoot_.empty()){
        ImGui::SameLine();
        const auto file=unityRoot_.filename().u8string();
        const auto pos=ImGui::GetCursorScreenPos();
        const auto width=std::max(1.f,ImGui::GetContentRegionAvail().x),height=ImGui::GetFrameHeight();
        ImGui::Dummy({width,height});
        UI::DrawLabel(ImGui::GetWindowDrawList(),pos,{pos.x+width,pos.y+height},file.c_str(),ImGui::GetColorU32(UI::Mint),true);
        UI::Tip(unityRoot_.u8string().c_str());
    }
    ImGui::Spacing();ImGui::SeparatorText(T("2   프로젝트당 한 번 설치","2   Install once per project"));
    if(unityInstalled_){
        ImGui::TextColored(UI::Mint,"%s",unityDeclared_?T("패키지 매니저에 이미 등록됨","Already listed in Package Manager"):T("가져오기 도구 설치됨","Project importer installed"));
        if(unityDeclared_)instruction(T("Unity에서 기존 패키지 경로를 확인하세요.","Check that Unity can resolve the existing package."));
    }else{
        instruction(T("Packages 아래에 가져오기 도구를 복사합니다. 기존 파일과 manifest.json은 변경하지 않습니다.",
            "Adds a copy of the importer to Packages. Existing files and manifest.json stay untouched."));
        ImGui::Spacing();ImGui::BeginDisabled(unityRoot_.empty());
        if(UI::IconButton("##install",UI::Icon::Layers,T("Unity 프로젝트에 패키지 추가","Add importer to the selected project"),false,
             T("가져오기 도구 설치","Install importer"),UiScale(176),unityRoot_.empty()?UI::Button::Surface:UI::Button::Accent)){
            perform([&]{
                const auto state=InstallUnityImporter(package,unityRoot_);
                unityInstalled_=state!=UnityImporter::Missing;unityDeclared_=state==UnityImporter::Declared;
            });
        }
        ImGui::EndDisabled();
    }
    ImGui::Spacing();ImGui::SeparatorText(T("3   장면 가져오기","3   Import a scene"));
    instruction(demo_?T("체험판은 원본 샘플만 복사합니다. 편집한 내용을 저장하려면 정식판이 필요합니다.",
              "The demo copies the original sample. Saving your own edits requires the full version."):
          T("Assets에 .lunaflow를 저장하세요. 다음에 Ctrl+S로 저장하면 Unity에서 다시 가져옵니다.",
              "Save a .lunaflow project in Assets. Press Ctrl+S after later edits to refresh the asset in Unity."));
    ImGui::Spacing();ImGui::BeginDisabled(!unityInstalled_);
    if(!demo_){
        if(UI::IconButton("##unity-save",UI::Icon::Save,T("Unity Assets에 프로젝트 저장","Save your project into Unity's Assets folder"),false,
                T("Assets에 저장…","Save to Assets…"),UiScale(176),unityInstalled_?UI::Button::Accent:UI::Button::Surface)){
            perform([&]{
                const auto name=projectPath_.empty()?fs::path("Project.lunaflow"):projectPath_.filename();
                if(SaveCurrentProject(true,unityRoot_/"Assets"/name)){
                    const auto rel=projectPath_.lexically_relative(unityRoot_/"Assets");
                    const bool outside=rel.empty()||*rel.begin()=="..";
                    unityNotice_=outside?T("저장했습니다. 파일을 Unity의 Assets로 복사하세요.","Saved outside Assets. Copy your file into Unity's Assets folder."):
                        T("저장했습니다. Unity에서 불러온 에셋을 씬으로 드래그하세요.","Saved. Drag the imported asset into a Unity scene.");
                }else if(error_){unityNotice_=status_;unityProblem_=true;}
            });
        }
        ImGui::SameLine();
    }
    if(UI::IconButton("##sample",UI::Icon::Copy,T("Assets/Courier.lunaflow 복사","Copy the original Courier to Assets"),false,
         T("샘플 복사","Copy sample"),UiScale(164),demo_&&unityInstalled_?UI::Button::Accent:UI::Button::Surface)){
        perform([&]{CopyUnitySample(package,unityRoot_);unityNotice_=T("Assets에 Courier.lunaflow를 복사했습니다.","Copied Courier.lunaflow to Assets.");});
    }
    ImGui::EndDisabled();
    if(!unityNotice_.empty()){
        ImGui::PushStyleColor(ImGuiCol_Text,unityProblem_?UI::Warning:UI::Mint);ImGui::TextWrapped("%s",unityNotice_.c_str());ImGui::PopStyleColor();
    }
    ImGui::Spacing();ImGui::TextWrapped("%s",T("Unity에서 컴파일이 끝나면 에셋을 Hierarchy로 드래그하고 Play를 누르세요.",
        "In Unity, wait for compilation, drag the imported asset into the Hierarchy and press Play."));
    ImGui::Spacing();
    if(ImGui::SmallButton(T("수동 설치용 package.json 경로 복사","Copy package.json path for manual installation"))){
        ImGui::SetClipboardText((package/"package.json").u8string().c_str());unityProblem_=false;
        unityNotice_=T("Unity의 Package Manager에서 디스크 설치를 선택해 붙여넣으세요.",
                       "In Unity's Package Manager, choose Install package from disk and paste the path.");
    }
    if(ImGui::IsKeyPressed(ImGuiKey_Escape,false))ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}
}

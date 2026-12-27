#include "App/EditorApp.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "App/UiTheme.h"
#include "App/UiKit.h"
#include <commdlg.h>
#include <shlobj.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace LunaFlow {
namespace {
std::filesystem::path PreferencesPath(bool demo){
    PWSTR path=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,KF_FLAG_DEFAULT,nullptr,&path)))
        throw std::runtime_error("Cannot locate your local application data.");
    auto root=std::filesystem::path(path)/L"LunaFlow";
    CoTaskMemFree(path);
    if(demo)root/=L"Demo";
    return root/L"EditorSettings.json";
}
}
EditorApp::EditorApp(HWND window,ID3D11Device* device,ID3D11DeviceContext* context,const std::filesystem::path& shaders,const std::filesystem::path& preferences,bool demo)
    :window_(window),demo_(demo) {
    settingsPath_=preferences.empty()?PreferencesPath(demo_):preferences;
    auto loadFrom=settingsPath_;
    if(preferences.empty()){
        connection_=LoadConnection();
        std::error_code ec;
        if(!demo_&&!std::filesystem::exists(settingsPath_,ec))loadFrom=AgentExecutable().parent_path()/L"EditorSettings.json";
    }
    std::error_code trackerError;
    hasMocap_=std::filesystem::is_regular_file(AgentExecutable().parent_path()/L"LunaFlow-Mocap"/L"Tracker"/L"tracker.py",trackerError);
    settings_=LoadSettings(loadFrom);
    renderer_.Initialize(device,context,shaders);renderer_.Resize(900,650);
    LoadDefaultCharacter();
}
void EditorApp::LoadDefaultCharacter(){
    auto p=MakeCourierProject();UseModel(std::move(p.model));
    camera_.target=p.cameraTarget;camera_.yaw=p.cameraYaw;camera_.pitch=p.cameraPitch;camera_.distance=p.cameraDistance;
    options_.skeleton=false;handleVisible_=false;
    const auto& bones=model_.skeleton.bones;
    const auto arm=std::find_if(bones.begin(),bones.end(),[&](const auto& b){return b.path==p.selectedBonePath;});
    if(arm!=bones.end())selectedBone_=static_cast<int>(arm-bones.begin());
    status_=demo_?T("체험판  ·  저장과 내보내기는 정식판에서 사용할 수 있습니다.","Demo  ·  Saving and export require the full version."):
        T("Space  재생     Ctrl+Space  미리보기     내보내기에서 Unity로 보내기","Space  Play     Ctrl+Space  Preview     Export to try this scene in Unity");
}
void EditorApp::DemoLimit(){
    status_=T("체험판에서는 저장할 수 없습니다. 내보내기에서 Unity용 샘플을 사용해 보세요.",
        "Saving and export require the full version. Use Export to try the included Unity sample.");
    error_=false;
}
void EditorApp::PumpMcp(){
    mcp_.Pump([this](const Json& tool){return McpTool(tool);});
}
const char* EditorApp::ClipLabel(const AnimationClip& c) const {
    if(c.id=="example-1"&&c.name=="Arm raise")return T("팔 올리기","Arm raise");
    if(c.id=="example-2"&&c.name=="Knee lift")return T("무릎 굽히기","Knee lift");
    if(c.id=="example-3"&&c.name=="Torso turn")return T("몸통 돌리기","Torso turn");
    if(c.id=="example-4"&&c.name=="Wave")return T("손 흔들기","Wave");
    if(c.id=="bind-pose"&&c.name=="Bind pose")return T("기준 자세","Bind pose");
    if(c.id=="courier-wave"&&c.name=="Signal wave")return T("손 흔들기","Signal wave");
    if(c.id=="courier-walk"&&c.name=="Walk cycle")return T("걷기","Walk cycle");
    if(c.id=="courier-jump"&&c.name=="Jet jump")return T("제트 점프","Jet jump");
    if(c.id=="courier-idle"&&c.name=="Idle")return T("대기","Idle");
    if(c.id=="demo-wave"&&c.name=="Wave / right hand")return T("손 흔들기","Wave");
    if(c.id=="demo-idle"&&c.name=="Idle / breathing")return T("대기 / 호흡","Idle / breathing");
    if(c.id=="demo-walk"&&c.name=="Walk / in place")return T("제자리 걷기","Walk / in place");
    if(c.id=="scene-motion"&&c.name=="Scene motion")return T("장면 애니메이션","Scene animation");
    if(c.id=="demo-cube"&&c.name=="Cube / rotation")return T("큐브 회전","Cube rotation");
    return c.name.c_str();
}
const char* EditorApp::ShapeLabel(Primitive p) const {
    switch(p) {
    case Primitive::Cube:return T("큐브","Cube");case Primitive::Sphere:return T("구","Sphere");
    case Primitive::Cylinder:return T("원기둥","Cylinder");case Primitive::Cone:return T("원뿔","Cone");
    case Primitive::Plane:return T("평면","Plane");case Primitive::Torus:return T("토러스","Torus");
    }return "";
}
void EditorApp::Try(const std::function<void()>& action) {
    error_=false;
    try{action();}catch(const std::exception& e){status_=std::string(T("작업 실패: ","Operation failed: "))+e.what();error_=true;}
}
void EditorApp::UseModel(ModelAsset next) {
    if(mocap_.active)throw std::runtime_error("Stop the webcam before replacing the scene.");
    SetReview(false);keyDrag_={};rangeDrag_={};target_=Target::Joint;tool_=Tool::Rotate;
    libraryTab_=LibraryTab::Motions;selectLibraryTab_=true;
    CancelAssistant();editPlan_=EditPlan{};hasProportionReport_=false;motionSource_.reset();
    renderer_.SetModel(next);model_=std::move(next);
    check_={};handleVisible_=true;options_.weights=false;boneFilter_[0]=0;
    selectedClip_=0;selectedBone_=0;time_=0;editBone_=-1;editClip_=-1;primitiveCount_=0;revealSelected_=true;selectedEffect_=-1;
    dirty_=false;bindPose_=false;playing_=false;draggingBone_=false;ClearHistory();nameClip_=-1;projectPath_.clear();selectedKeyTime_=-1;
    loop_=Clip().loop;
    sceneSession_=NewClipId();
    if(mcpReview_.Pending())mcpReview_.state="stale";
    agent_.Reset();ClearAssistantHistory();
    renderer_.FitCamera(camera_);camera_.orthographic=false;viewAxis_=-1;autoOrtho_=false;tween_=1;
    pose_=EvaluatePose(model_.skeleton,&Clip(),time_);status_.clear();
}
void EditorApp::AddShape(Primitive type) {
    Try([&]{
        ModelAsset next=model_;
        const float offset=static_cast<float>(primitiveCount_+1)*1.5f;
        const uint32_t bone=AddPrimitive(next,type,model_.meshes.empty()?XMFLOAT3{0,0,0}:XMFLOAT3{offset,0,0});
        CommitScene(std::move(next));++primitiveCount_;
        selectedBone_=static_cast<int>(bone);selectedEffect_=-1;editBone_=-1;playing_=false;bindPose_=false;tool_=Tool::Move;revealSelected_=true;
        SelectTarget(Target::Object);
        pose_=EvaluatePose(model_.skeleton,&Clip(),time_);FrameAll();dirty_=true;
        status_=std::string(ShapeLabel(type))+T(" 추가됨. 뷰포트에서 드래그해 이동하세요."," added. Drag it in the viewport to move.");
    });
}
void EditorApp::LoadModel(const std::filesystem::path& path) {
    RequestSceneChange([this,path]{Try([&]{UseModel(ImportScene(path,unitsToMeters_));status_=std::string(T("불러옴: ","Opened: "))+path.filename().u8string();});});
}
std::filesystem::path EditorApp::Dialog(bool save,const wchar_t* filter,const wchar_t* extension,const wchar_t* filename) {
    if(save&&demo_){DemoLimit();return {};}
    wchar_t file[32768]{};wcsncpy_s(file,filename,_TRUNCATE);
    OPENFILENAMEW ofn{};ofn.lStructSize=sizeof(ofn);ofn.hwndOwner=window_;ofn.lpstrFilter=filter;
    ofn.lpstrFile=file;ofn.nMaxFile=32768;ofn.lpstrDefExt=extension;
    ofn.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    const BOOL ok=save?GetSaveFileNameW(&ofn):GetOpenFileNameW(&ofn);
    const DWORD error=ok?0:CommDlgExtendedError();
    // Native dialogs run their own message loop while ImGui is paused. Key-up and
    // focus events may be queued or delivered to the dialog instead of the editor.
    ReleaseDialogInput();
    if(error)throw std::runtime_error("The file dialog could not be opened.");
    return ok?std::filesystem::path(file):std::filesystem::path{};
}
void EditorApp::ReleaseDialogInput() {
    auto& io=ImGui::GetIO();io.ClearEventsQueue();io.ClearInputKeys();io.ClearInputMouse();
}
void EditorApp::OpenCharacter() {Try([&]{auto p=Dialog(false,L"3D character (*.fbx;*.gltf;*.glb;*.obj)\0*.fbx;*.gltf;*.glb;*.obj\0All files\0*.*\0\0",L"fbx");if(!p.empty())LoadModel(p);});}
void EditorApp::SaveMotion() {Try([&]{auto p=Dialog(true,L"LunaFlow motion (*.json)\0*.json\0\0",L"json",L"motion.json");if(!p.empty()){SaveClip(p,model_.skeleton,Clip());status_=T("현재 동작을 저장했습니다. 전체 장면은 프로젝트로 저장하세요.","Current motion saved. Save the project to preserve the entire scene.");}});}
void EditorApp::ImportMotion() {Try([&]{
    auto p=Dialog(false,L"LunaFlow motion (*.json)\0*.json\0\0",L"json");
    if(p.empty())return;
    auto clip=LoadClip(p,model_.skeleton);
    UndoState previous;previous.clip=selectedClip_;previous.scene=std::make_shared<ModelAsset>(model_);
    model_.clips.push_back(std::move(clip));
    PushUndo(std::move(previous));dirty_=true;
    PickClip(static_cast<int>(model_.clips.size())-1);
    status_=T("동작을 불러왔습니다.","Motion imported.");
});}
void EditorApp::ExportBake() {Try([&]{auto p=Dialog(true,L"Final local poses (*.json)\0*.json\0\0",L"json",L"baked_motion.json");if(!p.empty()){SaveBake(p,model_.skeleton,BakeClip(model_.skeleton,Clip(),settings_.bakeFps));status_=T("최종 자세를 내보냈습니다.","Final poses exported.");}});}
void EditorApp::ExportSkeleton() {Try([&]{auto p=Dialog(true,L"Skeleton (*.json)\0*.json\0\0",L"json",L"skeleton.json");if(!p.empty()){SaveSkeleton(p,model_.skeleton);status_=T("뼈대 정보를 저장했습니다.","Skeleton saved.");}});}
void EditorApp::ExportImage() {Try([&]{auto p=Dialog(true,L"Preview image (*.png)\0*.png\0\0",L"png",L"preview.png");if(!p.empty()){renderer_.SaveScreenshot(p);status_=T("미리보기 이미지를 저장했습니다.","Preview image saved.");}});}
void EditorApp::ExportCharacter() {Try([&]{auto p=Dialog(true,L"FBX character (*.fbx)\0*.fbx\0\0",L"fbx",L"Character.fbx");if(!p.empty()){ExportFbx(p,model_,settings_.bakeFps);status_=T("캐릭터와 모든 동작을 FBX로 내보냈습니다.","Character and all motions exported to FBX.");}});}
// Upload the validated replacement first. Move the previous scene into
// history only after upload succeeds, so failed imports consume no undo step.
void EditorApp::CommitScene(ModelAsset next) {
    renderer_.SetModel(next);
    UndoState state;state.clip=selectedClip_;
    state.scene=std::make_shared<ModelAsset>(std::move(model_));
    model_=std::move(next);PushUndo(std::move(state));
    dirty_=true;editBone_=-1;selectedKeyTime_=-1;playing_=false;
}
void EditorApp::RememberEdit() {
    UndoState state{selectedClip_,Clip(),{}};
    if(target_==Target::Object)state.scene=std::make_shared<ModelAsset>(model_);
    PushUndo(std::move(state),true);
}
void EditorApp::TrimHistory(std::vector<UndoState>& history) {
    if(history.size()>32)history.erase(history.begin(),history.end()-32);
    size_t scenes=static_cast<size_t>(std::count_if(history.begin(),history.end(),[](const auto& item){return item.scene!=nullptr;}));
    // Older clip/FX entries may refer to a different skeleton or clip
    // ordering. Never discard a scene transition but keep its dependencies.
    while(scenes>4){
        const auto scene=std::find_if(history.begin(),history.end(),[](const auto& item){return item.scene!=nullptr;});
        history.erase(history.begin(),scene+1);--scenes;
    }
}
void EditorApp::PushUndo(UndoState state,bool coalesceDrag) {
    // A drag edits every frame; like Unity and Blender keep one undo step per gesture.
    const ImGuiID active=ImGui::GetCurrentContext()?ImGui::GetActiveID():0;
    redo_.clear();
    if(coalesceDrag&&active!=0&&active==undoDragId_)return;
    undoDragId_=coalesceDrag?active:0;
    if(state.scene||state.effects){state.bone=selectedBone_;state.target=target_;state.effect=selectedEffect_;}
    state.unsaved=dirty_;
    undo_.push_back(std::move(state));TrimHistory(undo_);
}
void EditorApp::ClearHistory(){undo_.clear();redo_.clear();undoDragId_=0;}
void EditorApp::Undo(){StepHistory(false);}
void EditorApp::Redo(){StepHistory(true);}
void EditorApp::StepHistory(bool redo) {
    if(Checking())FinishCheck(false);
    if(assistantActive_)CancelAssistant();
    auto& from=redo?redo_:undo_;auto& to=redo?undo_:redo_;
    if(from.empty())return;auto previous=std::move(from.back());from.pop_back();undoDragId_=0;
    const bool clipValid=previous.clip>=0&&previous.clip<static_cast<int>(model_.clips.size());
    UndoState current;current.unsaved=dirty_;current.clip=previous.effects||previous.scene?selectedClip_:previous.clip;
    if(previous.effects){
        current.effects=std::make_shared<std::vector<EffectData>>(model_.effects);
        current.effect=selectedEffect_;current.target=target_;current.bone=selectedBone_;
    }
    else if(previous.scene){
        current.scene=std::make_shared<ModelAsset>(model_);
        current.bone=selectedBone_;current.target=target_;current.effect=selectedEffect_;
    }
    else if(clipValid)current.value=model_.clips[static_cast<size_t>(previous.clip)];
    selectedKeyTime_=-1;keyDrag_={};rangeDrag_={};
    if(previous.effects||previous.scene||clipValid){to.push_back(std::move(current));TrimHistory(to);}
    if(previous.effects){
        model_.effects=std::move(*previous.effects);selectedEffect_=-1;
        if(target_==Target::Effect&&previous.effect>=0&&static_cast<size_t>(previous.effect)<model_.effects.size()&&
           (model_.effects[previous.effect].clipId.empty()||model_.effects[previous.effect].clipId==Clip().id))
            SelectEffect(previous.effect);
        dirty_=previous.unsaved;playing_=false;
        status_=redo?T("효과 수정을 다시 실행했습니다.","Effect edit redone."):T("효과 수정을 되돌렸습니다.","Effect edit undone.");
        return;
    }
    if(previous.scene){
        for(auto& clip:previous.scene->clips){auto existing=std::find_if(model_.clips.begin(),model_.clips.end(),[&](const auto& c){return c.id==clip.id;});clip.revision=std::max(clip.revision,existing!=model_.clips.end()?existing->revision:uint64_t{0})+1;}
        Try([&]{
            renderer_.SetModel(*previous.scene);model_=std::move(*previous.scene);
            selectedClip_=std::clamp(previous.clip,0,static_cast<int>(model_.clips.size()-1));
            const int last=static_cast<int>(model_.skeleton.bones.size())-1;
            selectedBone_=std::clamp(previous.bone<0?selectedBone_:previous.bone,0,std::max(0,last));
            selectedEffect_=std::min(previous.effect,static_cast<int>(model_.effects.size())-1);
            if(previous.bone>=0&&target_!=previous.target)SelectTarget(previous.target);
            revealSelected_=true;editBone_=-1;dirty_=previous.unsaved;SetTime(time_);
        });
        if(!error_){loop_=Clip().loop;nameClip_=-1;selectedKeyTime_=-1;status_=redo?T("장면 수정을 다시 실행했습니다.","Scene edit redone."):T("장면 수정을 되돌렸습니다.","Scene edit undone.");}
        return;
    }
    if(!clipValid)return;
    selectedClip_=previous.clip;previous.value.revision=Clip().revision+1;Clip()=std::move(previous.value);time_=std::min(time_,PlaybackDuration(Clip()));nameClip_=-1;loop_=Clip().loop;
    playing_=false;dirty_=previous.unsaved;editBone_=-1;pose_=EvaluatePose(model_.skeleton,&Clip(),time_);
    status_=redo?T("동작 수정을 다시 실행했습니다.","Motion edit redone."):T("마지막 동작 수정을 되돌렸습니다.","Last motion edit undone.");
}
void EditorApp::DuplicateClip() {
    Dispatch("duplicate_clip",{{"name",std::string(ClipLabel(Clip()))+T(" 복사본"," copy")}});
}
void EditorApp::Dispatch(const std::string& type,const Json& args) {
    Try([&]{
        const bool clipList=type=="new_clip"||type=="duplicate_clip"||type=="delete_clip";
        UndoState previous;previous.clip=selectedClip_;
        if(clipList)previous.scene=std::make_shared<ModelAsset>(model_);
        else previous.value=Clip();
        Json command={{"type",type},{"clipId",Clip().id},{"expectedRevision",Clip().revision},{"args",args}};
        const auto result=ApplyEditorCommand(model_.clips,model_.skeleton,command);
        if(type=="delete_clip"){
            const auto& removed=previous.scene->clips[previous.clip].id;
            model_.effects.erase(std::remove_if(model_.effects.begin(),model_.effects.end(),[&](const auto& effect){return effect.clipId==removed;}),model_.effects.end());
            selectedEffect_=-1;selectedClip_=std::min(selectedClip_,static_cast<int>(model_.clips.size()-1));
        }
        else {
            const auto id=result.at("clipId").get<std::string>();
            for(size_t i=0;i<model_.clips.size();++i)if(model_.clips[i].id==id)selectedClip_=static_cast<int>(i);
        }
        if(clipList){selectedKeyTime_=-1;bindPose_=false;}
        PushUndo(std::move(previous));
        dirty_=true;nameClip_=-1;editClip_=-1;loop_=Clip().loop;SetTime(std::min(time_,PlaybackDuration(Clip())));
        status_=T("동작 명령을 적용했습니다.","Motion command applied.");
    });
}
void EditorApp::OpenProject(std::filesystem::path path) {Try([&]{
    if(path.empty())path=Dialog(false,L"LunaFlow project (*.lunaflow;*.json)\0*.lunaflow;*.json\0\0",L"lunaflow");if(path.empty())return;
    auto document=std::make_shared<ProjectData>(LoadProject(path));RequestSceneChange([this,path,document]{auto& project=*document;UseModel(std::move(project.model));projectPath_=path;
    for(size_t i=0;i<model_.clips.size();++i)if(model_.clips[i].id==project.selectedClipId)selectedClip_=static_cast<int>(i);
    for(size_t i=0;i<model_.skeleton.bones.size();++i)if(model_.skeleton.bones[i].path==project.selectedBonePath)selectedBone_=static_cast<int>(i);
    camera_.target=project.cameraTarget;camera_.yaw=project.cameraYaw;camera_.pitch=project.cameraPitch;camera_.distance=project.cameraDistance;tween_=1;
    loop_=Clip().loop;SetTime(project.time);dirty_=false;status_=T("프로젝트를 복원했습니다.","Project restored.");});
});}
bool EditorApp::SaveCurrentProject(bool saveAs,const std::filesystem::path& suggested) {
    if(demo_){DemoLimit();return false;}
    bool saved=false;Try([&]{
    auto path=projectPath_;if(saveAs||path.empty())path=Dialog(true,L"LunaFlow project (*.lunaflow)\0*.lunaflow\0\0",L"lunaflow",suggested.empty()?L"Project.lunaflow":suggested.c_str());if(path.empty())return;
    ProjectData project;project.model=model_;project.selectedClipId=Clip().id;project.time=time_;
    const int bone=Checking()&&check_.previousBone>=0?check_.previousBone:selectedBone_;
    project.selectedBonePath=model_.skeleton.bones.at(bone).path;
    const auto camera=review_.active?review_.editCamera:CameraGoal();
    project.cameraTarget=camera.target;project.cameraYaw=camera.yaw;project.cameraPitch=camera.pitch;project.cameraDistance=camera.distance;
    SaveProject(path,project);projectPath_=path;
    // Saving moves the clean point even when there are entries on both stacks.
    for(auto& state:undo_)state.unsaved=true;
    for(auto& state:redo_)state.unsaved=true;
    undoDragId_=0;dirty_=false;saved=true;status_=T("전체 프로젝트를 저장했습니다.","Entire project saved.");
});return saved;}
void EditorApp::RequestSceneChange(std::function<void()> action){if(mocap_.active){status_=T("먼저 웹캠을 종료하세요.","Stop the webcam first.");error_=true;return;}if(dirty_)pendingSceneChange_=std::move(action);else Try(action);}
void EditorApp::PendingChanges() {
    // Closing during capture first releases the camera worker (PumpMocap); the unsaved prompt follows.
    if(mocap_.active)return;
    if((closeRequested_||pendingSceneChange_)&&!dirty_){if(closeRequested_){quitRequested_=true;closeRequested_=false;}else {auto action=std::move(pendingSceneChange_);pendingSceneChange_={};Try(action);}return;}
    if(closeRequested_||pendingSceneChange_)ImGui::OpenPopup("Unsaved###Unsaved");
    const auto* viewport=ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->GetCenter(),ImGuiCond_Appearing,{.5f,.5f});
    ImGui::SetNextWindowSizeConstraints({0,0},{viewport->WorkSize.x*.94f,viewport->WorkSize.y*.94f});
    if(ImGui::BeginPopupModal(T("저장하지 않은 변경###Unsaved","Unsaved changes###Unsaved"),nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
        const auto& style=ImGui::GetStyle();
        const char* save=T("저장","Save"),*discard=T("저장하지 않음","Discard"),*cancel=T("취소","Cancel");
        const float saveWidth=std::max(UiScale(100),ImGui::CalcTextSize(save).x+style.FramePadding.x*2);
        const float discardWidth=std::max(UiScale(100),ImGui::CalcTextSize(discard).x+style.FramePadding.x*2);
        const float cancelWidth=std::max(UiScale(100),ImGui::CalcTextSize(cancel).x+style.FramePadding.x*2);
        const float maxWidth=viewport->WorkSize.x*.94f-style.WindowPadding.x*2;
        const float rowWidth=saveWidth+discardWidth+cancelWidth+style.ItemSpacing.x*2;
        const bool stacked=rowWidth>maxWidth;
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX()+maxWidth);
        ImGui::TextUnformatted(demo_?T("체험판에서는 저장할 수 없습니다. 변경 내용을 버릴까요?","The demo cannot save projects. Discard these changes?"):T("현재 프로젝트의 변경 내용을 저장할까요?","Save changes to the current project?"));ImGui::PopTextWrapPos();
        auto proceed=[&]{if(closeRequested_)quitRequested_=true;else{auto action=std::move(pendingSceneChange_);pendingSceneChange_={};Try(action);}closeRequested_=false;ImGui::CloseCurrentPopup();};
        if(!demo_){if(ImGui::Button(save,{stacked?maxWidth:saveWidth,0})){if(SaveCurrentProject())proceed();}if(!stacked)ImGui::SameLine();}
        if(ImGui::Button(discard,{stacked?maxWidth:discardWidth,0}))proceed();if(!stacked)ImGui::SameLine();
        if(ImGui::Button(cancel,{stacked?maxWidth:cancelWidth,0})||ImGui::IsKeyPressed(ImGuiKey_Escape,false)){closeRequested_=false;pendingSceneChange_={};ImGui::CloseCurrentPopup();}ImGui::EndPopup();
    }
}
void EditorApp::SetTime(double t) {
    time_=std::clamp(t,0.0,PlaybackDuration(Clip()));playing_=false;editBone_=-1;
    pose_=EvaluatePose(model_.skeleton,bindPose_?nullptr:&Clip(),time_);
}
void EditorApp::CommitPose(bool updateQuaternion) {
    if(updateQuaternion)edit_.rotation=QuaternionFromDegrees(editAngles_);
    const int object=ObjectForBone(model_,static_cast<uint32_t>(selectedBone_));
    const bool placing=target_==Target::Object&&object>=0&&model_.objects[object].root==static_cast<uint32_t>(selectedBone_);
    if(placing){
        const auto current=EvaluatePose(model_.skeleton,&Clip(),time_).local[selectedBone_];
        const auto base=Decompose(Matrix(model_.skeleton.bones[selectedBone_].bindLocal)*XMMatrixInverse(nullptr,Matrix(current))*Matrix(edit_));SetObjectTransform(model_,static_cast<uint32_t>(selectedBone_),base);
    }else SetTransformKey(Clip(),static_cast<uint32_t>(selectedBone_),std::clamp(time_*Clip().speed,0.0,Clip().duration),edit_);
    dirty_=true;pose_=EvaluatePose(model_.skeleton,&Clip(),time_);error_=false;
    status_=placing?T("오브젝트 배치를 변경했습니다.","Object placement changed."):T("현재 프레임에 키프레임이 기록되었습니다.","Keyframe recorded at the current frame.");
}
bool& EditorApp::ChatVisible(){
    // Keep the user's preferred split for a normal display. On a short
    // display, let the request panel and inspector use the column in turn.
    return ImGui::GetIO().DisplaySize.y<UiScale(610)?showShortChat_:showChat_;
}
void EditorApp::Frame(float deltaTime) {
    if(Checking()&&!review_.active){
        if(mocap_.active||target_!=Target::Joint||assistantActive_)FinishCheck(false);
        else if(check_.playing)check_.time=std::fmod(check_.time+std::min(deltaTime,.25f),check_.clip.duration);
    }
    PumpMocap(deltaTime);
    // Webcam capture owns the pose; AI edits, playback and shortcuts wait until it stops.
    if(!mocap_.active)PumpAssistant(deltaTime);
    PumpHelpBot(deltaTime);
    PumpMcp();
    const auto selectedId=Clip().id;bool agentChanged=false;auto agentMessages=mocap_.active?std::vector<std::string>{}:agent_.Drain(model_,&agentChanged);
    if(!agentMessages.empty()){
        selectedClip_=std::min(selectedClip_,static_cast<int>(model_.clips.size()-1));
        for(size_t i=0;i<model_.clips.size();++i)if(model_.clips[i].id==selectedId)selectedClip_=static_cast<int>(i);
        for(auto& message:agentMessages)messages_.push_back({false,std::move(message),{}});
        if(agentChanged){
            for(auto& state:undo_)state.unsaved=true;
            redo_.clear();dirty_=true;
            if(review_.active)review_.clip=std::clamp(review_.clip,0,static_cast<int>(model_.clips.size())-1);
        }
        chatScroll_=true;editClip_=-1;time_=std::min(time_,PlaybackDuration(Clip()));
    }
    if(review_.active&&review_.playing){
        const double duration=PlaybackDuration(DisplayClip());
        review_.time+=std::min(deltaTime,.25f);
        if(duration>0&&review_.loop)review_.time=std::fmod(review_.time,duration);
        else if(review_.time>=duration){review_.time=duration;review_.playing=false;}
    }
    if(!review_.active&&playing_&&!bindPose_&&!mocap_.active){const double duration=PlaybackDuration(Clip());time_+=std::min(deltaTime,.25f);if(duration>0&&loop_)time_=std::fmod(time_,duration);else if(time_>=duration){time_=duration;playing_=false;}}
    auto& io=ImGui::GetIO();
    if(undoDragId_&&ImGui::GetActiveID()!=undoDragId_)undoDragId_=0;
    if(fileQueued_)ProcessFile();
    else if(mocap_.active)MocapShortcuts();
    else Shortcuts();
    UpdateCameraTween(deltaTime);flySpeedNotice_=std::max(flySpeedNotice_-deltaTime,0.0f);
    const auto* main=ImGui::GetMainViewport();ImGui::SetNextWindowPos(main->WorkPos);ImGui::SetNextWindowSize(main->WorkSize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2{UiScale(5),UiScale(5)});
    ImGui::Begin("LunaFlow",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_MenuBar|ImGuiWindowFlags_NoBringToFrontOnFocus|ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    ImGui::SetScrollY(0);
    ImGui::BeginDisabled(mocap_.active||Checking()||review_.active);MenuBar();ImGui::EndDisabled();
    ImGui::BeginDisabled(mocap_.active);ViewBar();ImGui::EndDisabled();
    const auto& style=ImGui::GetStyle();
    const float footerHeight=ImGui::GetTextLineHeight()+style.ItemSpacing.y*3+1+style.CellPadding.y*2+UiScale(2);
    const float height=std::max(ImGui::GetContentRegionAvail().y-footerHeight,1.0f);
    if(review_.active)ReviewView(height);
    else if(ImGui::BeginTable("workspace",3,ImGuiTableFlags_Resizable|ImGuiTableFlags_BordersInnerV|ImGuiTableFlags_SizingStretchProp)){
        ImGui::TableSetupColumn("Library",ImGuiTableColumnFlags_WidthStretch,.18f);
        ImGui::TableSetupColumn("Viewport",ImGuiTableColumnFlags_WidthStretch,.56f);
        ImGui::TableSetupColumn("Properties",ImGuiTableColumnFlags_WidthStretch,.26f);
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);ImGui::BeginDisabled(mocap_.active);
        const float outline=std::min(height*.36f,UiScale(305));
        const float maxTree=std::min(height*.64f,std::max(height*.28f,height-UiScale(238)));
        ImGui::SetNextWindowSizeConstraints({0,std::min(UiScale(95),height*.24f)},{FLT_MAX,maxTree});
        ImGui::BeginChild("scene-tree",{0,outline},ImGuiChildFlags_AlwaysUseWindowPadding|ImGuiChildFlags_ResizeY,ImGuiWindowFlags_NoScrollbar);
        SceneTree();
        const float treeHeight=ImGui::GetWindowHeight();
        ImGui::EndChild();
        ImGui::BeginChild("library",{0,std::max(1.f,height-treeHeight-style.ItemSpacing.y)},ImGuiChildFlags_AlwaysUseWindowPadding);
        Library();ImGui::EndChild();ImGui::EndDisabled();
        pose_=Checking()?EvaluatePose(model_.skeleton,&check_.clip,check_.time):EvaluatePose(model_.skeleton,bindPose_?nullptr:&Clip(),time_);
        // Live capture drives the viewport; while a take is under review the take itself loops instead.
        if(mocap_.active&&mocap_.review<0&&!mocap_.stopping)pose_=mocap_.capture.Preview();
        ImGui::TableSetColumnIndex(2);ImGui::BeginDisabled(mocap_.active);
        const float chatMinimum=std::min(UiScale(150),height*.5f);
        // A hidden assistant collapses to a one-line reopen bar, like a docked Blender region.
        const bool shortWindow=io.DisplaySize.y<UiScale(610);
        bool& chat=ChatVisible();
        const bool visible=chat&&!(shortWindow&&Checking());
        const bool inspector=showInspector_&&!(shortWindow&&visible);
        const float reopenBar=visible?0:ImGui::GetFrameHeight()+style.ItemSpacing.y;
        const float inspectorHeight=inspector?(visible?std::min(height*(target_==Target::Effect?.60f:.55f),
            std::max(height-chatMinimum-style.ItemSpacing.y,1.0f)):std::max(height-reopenBar,1.0f)):0;
        if(inspector){ImGui::BeginChild("inspector",{0,inspectorHeight},ImGuiChildFlags_AlwaysUseWindowPadding);Inspector();ImGui::EndChild();}
        ImGui::BeginDisabled(Checking()&&(!visible||target_==Target::Effect));
        if(visible){if(inspector)ImGui::Spacing();Chat(std::max(height-inspectorHeight-(inspector?style.ItemSpacing.y:0),1.0f));}
        else if(ImGui::Button(target_==Target::Effect?T("VFX AI 열기###ShowChat","Open VFX AI###ShowChat"):
            showCurves_?T("동작 곡선 열기###ShowChat","Motion curves###ShowChat"):T("동작 요청 열기###ShowChat","Motion assistant###ShowChat"),
                 {ImGui::GetContentRegionAvail().x,0}))chat=true;
        ImGui::EndDisabled();ImGui::EndDisabled();
        ImGui::TableSetColumnIndex(1);
        const float maxTimeline=std::max(height-ImGui::GetFrameHeight()*2-style.ItemSpacing.y,1.0f);
        const float minimumTimeline=std::min(TimelineMinimumHeight(ImGui::GetContentRegionAvail().x),maxTimeline);
        const float timelineHeight=std::clamp(height*.225f,minimumTimeline,maxTimeline);
        Viewport(std::max(height-timelineHeight-style.ItemSpacing.y,1.0f));ImGui::Spacing();ImGui::BeginDisabled(mocap_.active);Timeline(timelineHeight);ImGui::EndDisabled();
        ImGui::EndTable();
    }
    ImGui::Separator();
    char fps[80]{};std::snprintf(fps,sizeof(fps),"%.0f FPS  |  %.1f ms",io.Framerate,1000.0f/std::max(io.Framerate,1.0f));
    const float fpsWidth=settings_.showFps?ImGui::CalcTextSize(fps).x+style.ItemSpacing.x:0;
    const char* helpLabel=T("도우미###HelpBotButton","Helper###HelpBotButton");
    const float helpWidth=ImGui::CalcTextSize(helpLabel,nullptr,true).x+style.FramePadding.x*2+style.ItemSpacing.x;
    const float mcpWidth=mcp_.Enabled()?ImGui::CalcTextSize("MCP ON").x+style.FramePadding.x*2+style.ItemSpacing.x:0.f;
    ImGui::BeginChild("status",{std::max(ImGui::GetContentRegionAvail().x-fpsWidth-helpWidth-mcpWidth,1.0f),ImGui::GetTextLineHeight()},0,ImGuiWindowFlags_NoScrollbar);
    const char* ready=T("준비됨","Ready");
    const char* message=review_.active&&!error_?
        T("Space  재생 / 정지      ← →  한 프레임      F  전체 보기      Esc  편집으로",
          "Space  Play / pause      ← →  Step      F  Frame all      Esc  Back to edit"):
        status_.empty()?ready:status_.c_str();
    ImGui::TextColored(error_?UI::Warning:UI::Quiet,"%s%s",dirty_?T("저장 안 됨  ·  ","Unsaved  ·  "):"",message);
    if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",message);ImGui::EndChild();
    if(mcp_.Enabled()){
        ImGui::SameLine();ImGui::PushStyleColor(ImGuiCol_Text,UI::Mint);
        if(ImGui::SmallButton("MCP ON"))OpenConnections(true);
        ImGui::PopStyleColor();
        UI::Tip(T("MCP 권한 관리","Manage local agent access"));
    }
    if(settings_.showFps){ImGui::SameLine();ImGui::TextDisabled("%s",fps);}
    ImGui::SameLine();
    if(helpBot_.show)ImGui::PushStyleColor(ImGuiCol_Button,ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
    if(ImGui::SmallButton(helpLabel))ToggleHelpBot();
    if(helpBot_.show)ImGui::PopStyleColor();
    if(ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))ImGui::SetTooltip("%s",T("LunaFlow 사용법을 묻는 도우미 (Shift+F1)","Ask how to use LunaFlow (Shift+F1)"));
    ImGui::BeginDisabled(mocap_.active);Settings();Connections();UnityGuide();ReviewEdit();ShortcutHelp();FbxTools();ImGui::EndDisabled();PendingChanges();
    // Arrow keys belong to ImGui navigation only while a widget shows the nav cursor.
    const auto& g=*ImGui::GetCurrentContext();keyboardNav_=g.NavCursorVisible&&g.NavId!=0;
    ImGui::End();
    MocapPanel();
    HelpBotWindow();
}
}

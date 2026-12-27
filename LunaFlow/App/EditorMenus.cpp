#include "App/EditorApp.h"
#include "imgui.h"
#include "UiFonts.h"
#include "App/UiKit.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace LunaFlow {
void EditorApp::ExportActions(){
    if(ImGui::MenuItem(T("Unity 6로 보내기…","Send to Unity 6…")))showUnityGuide_=true;
    if(demo_){ImGui::Separator();ImGui::TextDisabled("%s",T("체험판은 원본 샘플만 제공","Demo includes the original sample only"));return;}
    if(ImGui::MenuItem(T("Unity FBX 묶음 (모델 + 동작 + VFX)...","Unity FBX bundle (model + motions + VFX)...")))ExportUnity();
    ImGui::Separator();
    if(ImGui::MenuItem(T("캐릭터 + 모든 동작 FBX...","Character + all motions FBX...")))ExportCharacter();
    char label[96];std::snprintf(label,sizeof(label),T("최종 자세 (%d FPS)...","Final poses (%d FPS)..."),settings_.bakeFps);
    if(ImGui::MenuItem(label))ExportBake();
    if(ImGui::MenuItem(T("뼈대 JSON...","Skeleton JSON...")))ExportSkeleton();
    if(ImGui::MenuItem(T("미리보기 PNG...","Preview PNG...")))ExportImage();
}
void EditorApp::AddActions() {
    ImGui::TextDisabled("%s",T("오브젝트 추가","Add object"));
    for(auto shape:{Primitive::Cube,Primitive::Sphere,Primitive::Cylinder,Primitive::Cone,Primitive::Plane,Primitive::Torus})if(ImGui::MenuItem(ShapeLabel(shape)))AddShape(shape);
    ImGui::Separator();if(ImGui::MenuItem(T("모델 / 소품 가져오기...","Import model / prop...")))ImportObject();
    ImGui::Separator();ImGui::TextDisabled("VFX");
    if(ImGui::MenuItem(T("파티클 시스템","Particle system"))){particlePreset_=0;AddParticlePreset();}
    if(ImGui::MenuItem(T("칼 궤적","Blade trail")))AddSceneEffect(EffectType::Trail);
    if(ImGui::MenuItem(T("스파크","Sparks")))AddSceneEffect(EffectType::Sparks);
    if(ImGui::MenuItem(T("오라","Aura")))AddSceneEffect(EffectType::Aura);
}
void EditorApp::MenuBar() {
    if(!ImGui::BeginMenuBar())return;
    const float h=ImGui::GetFrameHeight();
    const auto origin=ImGui::GetCursorScreenPos();
    DrawLunaFlowLogo(ImGui::GetWindowDrawList(),{origin.x,origin.y+(h-UiScale(22))*.5f},UiScale(22));
    ImGui::Dummy({UiScale(22),h});ImGui::SameLine(0,UiScale(6));
    ImGui::PushFont(UiFonts::semibold,17);ImGui::AlignTextToFramePadding();ImGui::TextUnformatted("LunaFlow");ImGui::PopFont();
    if(demo_){ImGui::SameLine(0,UiScale(5));ImGui::TextColored(UI::Gold,"%s",T("체험판","DEMO"));}
    ImGui::SameLine(0,UiScale(14));
    if(ImGui::BeginMenu(T("파일","File"))){
        if(ImGui::MenuItem(T("모델 가져오기...","Import model...")))showFbxImport_=true;
        ImGui::Separator();
        if(ImGui::BeginMenu(T("새 장면","New scene"))){
            if(ImGui::MenuItem(T("빈 장면","Empty scene")))RequestSceneChange([this]{UseModel(MakeEmptyScene());});
            if(ImGui::MenuItem(T("쿠리어 · 기본 캐릭터","Courier · Default character")))RequestSceneChange([this]{LoadDefaultCharacter();});
            if(ImGui::MenuItem(T("블록 캐릭터","Block mannequin")))RequestSceneChange([this]{UseModel(MakeDemoScene());});
            ImGui::EndMenu();
        }
        if(ImGui::MenuItem(T("프로젝트 열기...","Open project..."),"Ctrl+O"))OpenProject();
        if(ImGui::MenuItem(T("프로젝트 저장","Save project"),"Ctrl+S",false,!demo_))SaveCurrentProject();
        if(ImGui::MenuItem(T("다른 이름으로 저장...","Save project as..."),"Ctrl+Shift+S",false,!demo_))SaveCurrentProject(true);
        ImGui::Separator();
        if(ImGui::MenuItem(T("캐릭터 불러오기...","Open character...")))OpenCharacter();
        ImGui::Separator();
        if(ImGui::MenuItem(T("동작 가져오기...","Import motion...")))ImportMotion();
        if(ImGui::MenuItem(T("현재 동작 저장...","Save current motion..."),nullptr,false,!demo_))SaveMotion();
        if(ImGui::BeginMenu(T("내보내기","Export"))){
            ExportActions();
            ImGui::EndMenu();
        }
        ImGui::Separator();if(ImGui::MenuItem(T("종료","Exit")))PostMessageW(window_,WM_CLOSE,0,0);
        ImGui::EndMenu();
    }
    if(ImGui::BeginMenu(T("편집","Edit"))){
        if(ImGui::MenuItem(T("실행 취소","Undo"),"Ctrl+Z",false,!undo_.empty()))Undo();
        if(ImGui::MenuItem(T("다시 실행","Redo"),"Ctrl+Y",false,!redo_.empty()))Redo();
        ImGui::Separator();
        if(target_==Target::Effect){
            const bool effect=selectedEffect_>=0&&selectedEffect_<static_cast<int>(model_.effects.size());
            if(ImGui::MenuItem(T("효과 복제","Duplicate effect"),"Ctrl+D",false,effect))DuplicateEffect();
            if(ImGui::MenuItem(T("효과 삭제","Delete effect"),"Del",false,effect))DeleteEffect();
        }else{
            if(ImGui::MenuItem(T("현재 프레임에 키 추가","Insert key"),"K",false,!model_.skeleton.bones.empty()&&!bindPose_))InsertKey();
            if(ImGui::MenuItem(T("선택한 키 삭제","Delete selected key"),"Del",false,selectedKeyTime_>=0))DeleteSelectedKey();
            if(ImGui::MenuItem(T("이전 키프레임으로","Previous keyframe"),"Alt+,"))JumpKey(-1);
            if(ImGui::MenuItem(T("다음 키프레임으로","Next keyframe"),"Alt+."))JumpKey(1);
        }
        ImGui::Separator();
        if(ImGui::MenuItem(T("동작 복제","Duplicate motion"),target_==Target::Joint?"Ctrl+D":nullptr))DuplicateClip();
        if(ImGui::MenuItem(T("새 동작","New motion")))Dispatch("new_clip",{{"name",T("새 동작","New motion")}});
        ImGui::Separator();
        const int object=ObjectForBone(model_,static_cast<uint32_t>(selectedBone_));
        if(ImGui::MenuItem(T("캐릭터 자동 리깅","Auto rig character"),nullptr,false,NeedsAutoRig(model_,object)))AutoRigCharacter();
        if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
            ImGui::SetTooltip("%s",T("뼈대가 없는 메시 캐릭터에 사람형 뼈대와 스킨 가중치를 만듭니다.","Builds a humanoid skeleton and skin weights for an unrigged mesh character."));
        if(ImGui::MenuItem(T("기본 캐릭터 스킨 보정","Refit default skin"),nullptr,false,HasDefaultRig(model_,object)))RepairCharacterSkin();
        ImGui::EndMenu();
    }
    if(ImGui::BeginMenu(T("추가","Add"))){
        AddActions();
        ImGui::EndMenu();
    }
    if(ImGui::BeginMenu(T("보기","View"))){
        ImGui::MenuItem(T("격자","Grid"),nullptr,&options_.grid);
        ImGui::MenuItem(T("뼈대","Skeleton"),nullptr,&options_.skeleton);
        ImGui::MenuItem(T("와이어프레임","Wireframe"),nullptr,&options_.wireframe);
        ImGui::MenuItem(T("스튜디오 색상","Studio colors"),nullptr,&options_.studio,renderer_.HasStudioColors());
        ImGui::MenuItem(T("스킨 가중치","Skin weights"),nullptr,&options_.weights,target_==Target::Joint);
        ImGui::Separator();ImGui::MenuItem(T("속성 패널","Inspector"),nullptr,&showInspector_);
        if(target_!=Target::Effect&&ImGui::MenuItem(T("동작 곡선","Motion curves"),nullptr,ChatVisible()&&showCurves_)){
            ChatVisible()=!ChatVisible()||!showCurves_;showCurves_=true;
        }
        if(ImGui::MenuItem(T("도우미 패널","Assistant"),nullptr,ChatVisible()&&(!showCurves_||target_==Target::Effect))){
            ChatVisible()=!ChatVisible()||(showCurves_&&target_!=Target::Effect);
            if(target_!=Target::Effect)showCurves_=false;
        }
        if(hasMocap_&&ImGui::MenuItem(T("웹캠 모션캡처...","Webcam motion capture..."),nullptr,mocap_.show)) {
            if(mocap_.show&&!mocap_.active)mocap_.show=false;
            else OpenMocap();
        }
        ImGui::Separator();
        if(ImGui::MenuItem(T("선택 항목 보기","Frame selected"),"F"))FrameSelected();
        if(ImGui::MenuItem(T("전체 보기","Frame all"),"Shift+F"))FrameAll();
        if(ImGui::MenuItem(T("기본 시점으로","Reset view")))ResetView();
        if(ImGui::BeginMenu(T("시점","Viewpoint"))){
            struct Entry { const char* korean; const char* english; const char* key; int axis; };
            static const Entry entries[]={
                {"정면","Front","Numpad 1",ViewFront},{"후면","Back","Ctrl+Numpad 1",ViewBack},
                {"우측","Right","Numpad 3",ViewRight},{"좌측","Left","Ctrl+Numpad 3",ViewLeft},
                {"상단","Top","Numpad 7",ViewTop},{"하단","Bottom","Ctrl+Numpad 7",ViewBottom}};
            for(const auto& entry:entries)if(ImGui::MenuItem(T(entry.korean,entry.english),entry.key,viewAxis_==entry.axis))SnapView(entry.axis);
            ImGui::Separator();
            if(ImGui::MenuItem(T("반대편에서 보기","Opposite side"),"Numpad 9"))ViewOpposite();
            ImGui::EndMenu();
        }
        if(ImGui::MenuItem(T("직교 투영","Orthographic"),"Numpad 5",CameraGoal().orthographic))ToggleOrthographic();
        ImGui::EndMenu();
    }
    if(ImGui::BeginMenu(T("설정","Settings"))){if(ImGui::MenuItem(T("환경 설정...","Preferences...")))showSettings_=true;if(ImGui::MenuItem(T("AI 연결…","AI connections…")))OpenConnections();ImGui::EndMenu();}
    if(ImGui::BeginMenu(T("도움말","Help"))){
        if(ImGui::MenuItem(T("LunaFlow 도우미","LunaFlow helper"),"Shift+F1",helpBot_.show))ToggleHelpBot();
        if(ImGui::MenuItem(T("단축키 보기","Keyboard shortcuts"),"F1"))showShortcuts_=true;
        ImGui::EndMenu();
    }
    const auto filename=projectPath_.empty()?std::filesystem::path(settings_.korean?L"제목 없는 프로젝트":L"Untitled project"):
                                            projectPath_.filename();
    const auto title=filename.u8string();
    if(window_){
        const auto caption=(dirty_?L"* ":L"")+filename.wstring()+(demo_?L"  -  LunaFlow Demo":L"  -  LunaFlow");
        if(caption!=windowTitle_){
            SetWindowTextW(window_,caption.c_str());
            windowTitle_=caption;
        }
    }
    const float available=ImGui::GetWindowWidth()-ImGui::GetCursorPosX()-UiScale(28);
    if(available>UiScale(96)){
        const float w=std::min(available,ImGui::CalcTextSize(title.c_str()).x+UiScale(14));
        const float start=ImGui::GetWindowWidth()-w-UiScale(13);
        ImGui::SameLine(start);
        const auto pos=ImGui::GetCursorScreenPos();
        ImGui::Dummy({w,h});
        if(dirty_)ImGui::GetWindowDrawList()->AddCircleFilled({pos.x+UiScale(4),pos.y+h*.5f},UiScale(3),ImGui::GetColorU32(UI::Gold));
        UI::DrawLabel(ImGui::GetWindowDrawList(),{pos.x+UiScale(13),pos.y},{pos.x+w,pos.y+h},title.c_str(),ImGui::GetColorU32(UI::Quiet));
        UI::Tip(dirty_?T("저장하지 않은 변경 사항","Unsaved changes"):title.c_str());
    }
    ImGui::EndMenuBar();
}
void EditorApp::SelectTarget(Target target) {
    if(Checking()&&target!=Target::Joint)FinishCheck(false);
    const bool changed=target_!=target;
    target_=target;
    libraryTab_=target==Target::Effect?LibraryTab::Effects:LibraryTab::Motions;
    selectLibraryTab_=true;
    if(target!=Target::Joint)options_.weights=false;
    if(changed){
        handleVisible_=true;
        tool_=target==Target::Joint?Tool::Rotate:Tool::Move;
    }
    keyDrag_={};rangeDrag_={};draggingBone_=false;gizmoWasUsing_=false;
    selectedKeyTime_=-1;editBone_=-1;
    if(target!=Target::Effect){selectedEffect_=-1;return;}
    showInspector_=true;options_.showEffects=true;bindPose_=false;
    const auto belongs=[&](const EffectData& e){return e.clipId.empty()||e.clipId==Clip().id;};
    if(selectedEffect_<0||selectedEffect_>=static_cast<int>(model_.effects.size())||!belongs(model_.effects[selectedEffect_])){
        // Opening Effects must not redirect a new preset to an unrelated
        // existing effect, e.g. from the selected hand to the first foot.
        const auto effect=std::find_if(model_.effects.begin(),model_.effects.end(),[&](const EffectData& e){
            return belongs(e)&&e.bone==static_cast<uint32_t>(selectedBone_);
        });
        selectedEffect_=effect!=model_.effects.end()?static_cast<int>(effect-model_.effects.begin()):-1;
    }
    SelectEffect(selectedEffect_);
}

void EditorApp::ViewBar() {
    using namespace UI;
    const float width=ImGui::GetContentRegionAvail().x,h=ImGui::GetFrameHeight();
    const float gap=ImGui::GetStyle().ItemSpacing.x;
    const bool label=width>UiScale(785);
    const float fileWidth=label?UiScale(settings_.korean?114.f:128.f):h,saveWidth=label?UiScale(79):h;
    const float rightWidth=review_.active?h*3+fileWidth+gap*3:
        h*2+fileWidth*2+saveWidth+gap*4+UiScale(10);
    const float tabs=std::max(1.f,width-rightWidth-gap);
    ImGui::PushStyleColor(ImGuiCol_ChildBg,Clear);
    ImGui::BeginChild("mode-row",{tabs,h+UiScale(1)},0,ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,ImVec2{UiScale(width>UiScale(735)?16.f:8.f),ImGui::GetStyle().FramePadding.y});
    if(ImGui::BeginTabBar("views",ImGuiTabBarFlags_NoCloseWithMiddleMouseButton|ImGuiTabBarFlags_DrawSelectedOverline)){
        const bool select=selectViewTab_;selectViewTab_=false;
        auto tab=[&](const char* title,bool review){
            const auto flags=select&&review_.active==review?ImGuiTabItemFlags_SetSelected:ImGuiTabItemFlags_None;
            if(ImGui::BeginTabItem(title,nullptr,flags)){
                if(!select&&review_.active!=review)SetReview(review);
                ImGui::EndTabItem();
            }
            Tip(review?T("편집 표시 없이 동작과 효과 재생  Ctrl+Space","Preview motion and effects  Ctrl+Space"):
                       T("편집 시점으로 복귀  Esc","Back to editing  Esc"));
        };
        tab(T("편집###Edit","Edit###Edit"),false);
        tab(T("미리보기###Preview","Preview###Preview"),true);
        ImGui::EndTabBar();
    }
    ImGui::PopStyleVar();ImGui::EndChild();ImGui::PopStyleColor();
    ImGui::SameLine();
    if(review_.active){
        if(IconButton("##review-frame",Icon::Frame,T("전체 보기  F","Frame all  F")))FrameAll();
        ImGui::SameLine();ImGui::BeginDisabled(!renderer_.HasStudioColors());
        if(IconButton("##review-studio",Icon::Eye,T("스튜디오 색상","Studio colors"),review_.studio))review_.studio=!review_.studio;
        ImGui::EndDisabled();ImGui::SameLine();ImGui::BeginDisabled(Checking());
        if(IconButton("##review-fx",Icon::Layers,T("효과 표시","Show effects"),review_.effects&&!Checking()))review_.effects=!review_.effects;
        ImGui::EndDisabled();ImGui::SameLine();
        if(demo_){
            if(IconButton("##review-sample",Icon::Export,T("Unity 샘플 복사","Copy the Unity sample"),false,label?"Unity 6":nullptr,fileWidth,Button::Surface))showUnityGuide_=true;
        }else if(IconButton("##review-save",Icon::Export,T("표시된 프레임을 PNG로 저장","Save this frame to PNG"),false,
                      label?T("이미지 저장","Save PNG"):nullptr,fileWidth,Button::Surface))ExportImage();
        return;
    }
    ImGui::BeginDisabled(Checking());
    ImGui::BeginDisabled(undo_.empty());
    if(IconButton("##undo",Icon::Undo,T("실행 취소  Ctrl+Z","Undo  Ctrl+Z")))Undo();
    ImGui::EndDisabled();ImGui::SameLine();ImGui::BeginDisabled(redo_.empty());
    if(IconButton("##redo",Icon::Redo,T("다시 실행  Ctrl+Y","Redo  Ctrl+Y")))Redo();
    ImGui::EndDisabled();ImGui::SameLine(0,gap+UiScale(9));
    if(IconButton("##open-fbx",Icon::Import,T("모델 가져오기  ·  FBX, glTF, GLB, OBJ 파일을 끌어놓을 수도 있습니다.","Import model  ·  You can also drop an FBX, glTF, GLB or OBJ file."),false,label?T("모델 가져오기","Import model"):nullptr,fileWidth,Button::Surface))showFbxImport_=true;
    ImGui::SameLine();
    if(demo_){
        if(IconButton("##limit",Icon::Eye,T("체험판에서는 저장과 내보내기가 제한됩니다.","Demo mode · Saving and export require the full version."),false,label?T("체험판","Demo"):nullptr,saveWidth,Button::Plain))DemoLimit();
    }else if(IconButton("##save",Icon::Save,T("프로젝트 저장  Ctrl+S","Save project  Ctrl+S"),false,label?T("저장","Save"):nullptr,saveWidth,Button::Surface))SaveCurrentProject();
    ImGui::SameLine();
    if(demo_){
        if(IconButton("##export-demo",Icon::Export,T("Unity 샘플 가져오기","Try the Unity sample"),false,label?"Unity 6":nullptr,fileWidth,Button::Accent))showUnityGuide_=true;
    }else if(IconButton("##export",Icon::Export,T("내보내기","Export"),false,label?T("내보내기","Export"):nullptr,fileWidth,Button::Accent))ImGui::OpenPopup("export-actions");
    if(ImGui::BeginPopup("export-actions")){ExportActions();ImGui::EndPopup();}
    ImGui::EndDisabled();
}
void EditorApp::SavePreferences() {Try([&]{SaveSettings(settingsPath_,settings_);status_=T("설정을 저장했습니다.","Preferences saved.");});}
void EditorApp::Settings() {
    if(showSettings_){ImGui::OpenPopup("Preferences###Preferences");showSettings_=false;}
    if(!ImGui::IsPopupOpen("Preferences###Preferences"))return;
    ImGui::SetNextWindowSize({UiScale(570),0},ImGuiCond_Appearing);
    bool open=true;
    if(ImGui::BeginPopupModal(T("환경 설정###Preferences","Preferences###Preferences"),&open,ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoSavedSettings)){
        ImGui::SeparatorText(T("일반","GENERAL"));
        ImGui::TextUnformatted(T("언어","Language"));ImGui::SameLine(UiScale(190));ImGui::SetNextItemWidth(UiScale(320));
        int language=settings_.korean?0:1;const char* languages[]={"한국어","English"};
        if(ImGui::Combo("##language",&language,languages,2)){SetLanguage(language==0);SavePreferences();}
        ImGui::Spacing();ImGui::SeparatorText(T("화면 성능","DISPLAY"));
        ImGui::Checkbox(T("수직 동기화 (VSync)","Vertical sync (VSync)"),&settings_.vsync);
        const int rates[]={0,60,120,144,165,240};const char* rateLabels[]={T("제한 없음","Unlimited"),"60 FPS","120 FPS","144 FPS","165 FPS","240 FPS"};
        int frame=0;for(int i=0;i<6;++i)if(settings_.frameLimit==rates[i])frame=i;
        ImGui::TextUnformatted(T("화면 FPS 상한","Display frame limit"));ImGui::SameLine(UiScale(190));ImGui::SetNextItemWidth(UiScale(320));
        if(ImGui::Combo("##limit",&frame,rateLabels,6))settings_.frameLimit=rates[frame];
        ImGui::Checkbox(T("상태 표시줄에 실제 FPS 표시","Show measured FPS in status bar"),&settings_.showFps);
        ImGui::TextWrapped("%s",T("VSync를 켜면 모니터 주사율에 맞춥니다. 실제 FPS는 장면 복잡도와 GPU에 따라 달라집니다.","VSync follows the monitor refresh rate. Measured FPS depends on the scene and GPU."));
        ImGui::Spacing();ImGui::SeparatorText(T("애니메이션","ANIMATION"));
        const int sampleRates[]={24,30,60,120,240};const char* samples[]={"24 FPS","30 FPS","60 FPS","120 FPS","240 FPS"};
        auto sampleCombo=[&](const char* label,const char* id,int& value){int selected=2;for(int i=0;i<5;++i)if(value==sampleRates[i])selected=i;ImGui::TextUnformatted(label);ImGui::SameLine(UiScale(190));ImGui::SetNextItemWidth(UiScale(320));if(ImGui::Combo(id,&selected,samples,5))value=sampleRates[selected];};
        sampleCombo(T("타임라인 프레임 격자","Timeline frame grid"),"##timeline-fps",settings_.timelineFps);
        sampleCombo(T("내보내기 샘플링","Export sampling"),"##bake-fps",settings_.bakeFps);
        ImGui::TextWrapped("%s",T("내보내기 FPS는 키를 샘플링하는 간격입니다. 화면 FPS를 제한하지 않습니다.","Export FPS controls pose sampling density. It does not limit display FPS."));
        ImGui::Spacing();ImGui::SeparatorText(T("가져오기","IMPORT"));
        const float scales[]={1,.01f,.001f};const char* scaleLabels[]={T("자동 (추가 배율 없음)","Automatic (no correction)"),"x0.01","x0.001"};
        int scale=unitsToMeters_==1?0:unitsToMeters_==.01f?1:2;ImGui::SetNextItemWidth(-1);
        if(ImGui::Combo("##units",&scale,scaleLabels,3))unitsToMeters_=scales[scale];
        ImGui::TextWrapped("%s",T("FBX 단위는 자동으로 미터로 변환됩니다. 추가 배율은 다음 불러오기에 적용됩니다.","FBX units are converted to meters automatically. Extra scale applies on the next import."));
        ImGui::Spacing();ImGui::SeparatorText(T("조작","CONTROLS"));
        ImGui::TextWrapped("%s",T("우클릭 드래그 또는 Alt+좌클릭 드래그: 회전 / Alt+우클릭 드래그: 확대·축소\n우클릭+WASD: 카메라 이동 / Q/E: 아래/위 / Shift: 빠르게 / 이동 중 휠: 이동 속도\n가운데 드래그·빈 공간 좌클릭 드래그: 화면 이동 / 휠: 확대·축소\n우측 상단 축 기즈모: 클릭하면 정면·측면·상단 시점, 드래그하면 회전\nF: 선택 항목 보기 / Shift+F: 전체 보기 / 숫자패드 1·3·7: 시점 / 5: 직교\n뼈대 좌클릭: 선택·조작 / W/E/R: 이동/회전/크기 / X: 월드·로컬\n좌우 화살표: 프레임 이동 / 위아래 화살표: 키프레임 이동 / K: 키 추가 / Del: 키 삭제\n회전 링·속성 숫자 드래그: 화면 가장자리에서 커서 순환\nSpace: 재생·정지 / Ctrl+Z·Ctrl+Y: 되돌리기·다시 실행 / Ctrl+S: 저장 / F1: 전체 단축키",
            "RMB drag or Alt+LMB drag: orbit / Alt+RMB drag: zoom\nRMB+WASD: fly / Q/E: down/up / Shift: faster / wheel while flying: fly speed\nMMB drag or LMB drag on background: pan / wheel: zoom\nAxis gizmo (top right): click for front/side/top views, drag to orbit\nF: frame selected / Shift+F: frame all / Numpad 1, 3, 7: views / 5: orthographic\nLMB on a joint: select / W/E/R: move/rotate/scale / X: world/local\nLeft/Right arrows: step frames / Up/Down arrows: jump keys / K: insert key / Del: delete key\nRotation rings and numeric drags wrap at screen edges\nSpace: play/pause / Ctrl+Z, Ctrl+Y: undo, redo / Ctrl+S: save / F1: all shortcuts"));
        ImGui::Spacing();if(ImGui::Button(T("저장 후 닫기","Save & close"),{-1,0})){SavePreferences();ImGui::CloseCurrentPopup();}
        ImGui::EndPopup();
    }
    if(!open)SavePreferences();
}
void EditorApp::ChatMessages(const std::vector<Message>& list,const char* assistant) {
    const ImVec4 muted=ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);
    for(size_t i=0;i<list.size();++i){
        const auto& m=list[i];ImGui::PushID(static_cast<int>(i));
        auto* draw=ImGui::GetWindowDrawList();const float pad=UiScale(6),right=ImGui::GetCursorScreenPos().x+ImGui::GetContentRegionAvail().x;
        if(m.user){draw->ChannelsSplit(2);draw->ChannelsSetCurrent(1);ImGui::Dummy({0,pad*.5f});ImGui::Indent(pad);ImGui::BeginGroup();}
        ImGui::TextColored(m.user?UI::Quiet:UI::Mint,"%s",m.user?T("나","You"):assistant);
        if(!m.target.empty()){ImGui::SameLine();ImGui::TextDisabled("%s",m.target.c_str());}
        if(!m.user&&m.thought>=0){
            ImGui::PushStyleColor(ImGuiCol_Text,muted);
            const bool open=m.thought<1?ImGui::TreeNode("thought","%s",T("잠시 생각함","Thought for a moment")):ImGui::TreeNode("thought",T("%.0f초 동안 생각함","Thought for %.0fs"),std::round(m.thought));
            if(open){for(const auto& step:m.activity){ImGui::Bullet();ImGui::TextWrapped("%s",step.c_str());}ImGui::TreePop();}
            ImGui::PopStyleColor();
        }
        ImGui::PushTextWrapPos(m.user?right-pad-ImGui::GetWindowPos().x:0.0f);ImGui::TextUnformatted(m.text.c_str());ImGui::PopTextWrapPos();
        if(m.user){
            ImGui::EndGroup();ImGui::Unindent(pad);const ImVec2 a=ImGui::GetItemRectMin(),b=ImGui::GetItemRectMax();
            draw->ChannelsSetCurrent(0);draw->AddRectFilled({a.x-pad,a.y-pad*.5f},{right,b.y+pad*.5f},ImGui::GetColorU32(UI::Field),UiScale(2));
            draw->ChannelsMerge();ImGui::Dummy({0,pad*.5f});
        }
        ImGui::Spacing();ImGui::PopID();
    }
}
void EditorApp::SendPrompt() {
    std::string text=prompt_;if(text.find_first_not_of(" \t\r\n")==std::string::npos)return;
    if(SendAssistant(text))prompt_[0]=0;
}
void EditorApp::Chat(float height) {
    if(target_==Target::Effect){VfxAgentChat(height);return;}
    if(showCurves_||Checking()){Curves(height);return;}
    using namespace UI;
    ImGui::BeginChild("ai-chat",{0,height},ImGuiChildFlags_AlwaysUseWindowPadding,
                      ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse);
    const float w=ImGui::GetContentRegionAvail().x,h=ImGui::GetFrameHeight();
    const float right=ImGui::GetCursorPosX()+w;
    const auto& style=ImGui::GetStyle();
    const bool compact=height<UiScale(275);
    ImGui::AlignTextToFramePadding();
    Heading(w>=UiScale(244)?T("동작 요청","Motion assistant"):T("요청","Ask"));
    ImGui::SameLine(std::max(ImGui::GetCursorPosX(),right-h*3-style.ItemSpacing.x*2));
    if(IconButton("##show-curves",Icon::Curve,T("동작 곡선","Motion curves")))showCurves_=true;
    ImGui::SameLine();
    if(IconButton("##connections",Icon::Tuning,T("AI 연결 · API 키 또는 MCP","AI connections · API key or MCP")))OpenConnections();
    ImGui::SameLine();
    if(IconButton("##hide-chat",Icon::Down,T("요청 패널 숨기기","Hide assistant")))ChatVisible()=false;
    ImGui::Separator();
    const float remaining=ImGui::GetContentRegionAvail().y;
    const float inputHeight=std::clamp(remaining*.31f,UiScale(38),UiScale(89));
    const float footer=h+inputHeight+style.ItemSpacing.y*2+UiScale(1);
    const float listHeight=std::max(remaining-footer,1.0f);
    bool focus=false;
    ImGui::BeginChild("conversation",{0,listHeight});
    if(messages_.empty()&&!assistantActive_){
        if(!compact){
            ImGui::Spacing();
            const float width=ImGui::GetContentRegionAvail().x;
            const auto pos=ImGui::GetCursorScreenPos();
            ImGui::Dummy({width,h});
            DrawIcon(ImGui::GetWindowDrawList(),Icon::Film,{pos.x+UiScale(9),pos.y+h*.5f},UiScale(16),ImGui::GetColorU32(Quiet));
            DrawLabel(ImGui::GetWindowDrawList(),{pos.x+UiScale(25),pos.y},{pos.x+width,pos.y+h},
                      ClipLabel(Clip()),ImGui::GetColorU32(ImGuiCol_Text),true);
            ImGui::Spacing();
        }
        auto example=[&](const char* label,const char* draft){
            const auto p=ImGui::GetCursorScreenPos();const float width=ImGui::GetContentRegionAvail().x;
            ImGui::PushID(label);
            if(ImGui::Selectable("##example",false,0,{width,h})){
                strncpy_s(prompt_,draft,_TRUNCATE);focus=true;
            }
            auto* draw=ImGui::GetWindowDrawList();
            const auto color=ImGui::GetColorU32(ImGui::IsItemHovered()?Mint:Quiet);
            DrawIcon(draw,Icon::Right,{p.x+UiScale(8),p.y+h*.5f},UiScale(15),color);
            DrawLabel(draw,{p.x+UiScale(24),p.y},{p.x+width,p.y+h},label,color);
            Tip(draft);ImGui::PopID();
        };
        example(T("오른손으로 3초간 인사하기","Wave with the right hand for 3 s"),
                T("오른손으로 자연스럽게 인사해 줘. 3초 길이로 만들어 줘.","Create a natural 3-second wave with the right hand."));
        example(T("숨을 천천히 쉬는 대기 자세","Idle with slow breathing"),
                T("몸이 천천히 호흡하는 차분한 대기 동작을 만들어 줘.","Create a relaxed idle animation with gentle breathing."));
    }
    ChatMessages(messages_,"LunaFlow");
    if(!assistantVfx_)AssistantProgress();
    else if(assistantActive_)ImGui::TextWrapped("%s",T("VFX 작업을 마치거나 중지한 뒤 요청할 수 있습니다.","Finish or stop the current VFX task to send a request."));
    if(chatScroll_){ImGui::SetScrollHereY(1);chatScroll_=false;}
    ImGui::EndChild();
    const auto start=ImGui::GetCursorScreenPos();
    if(focus)ImGui::SetKeyboardFocusHere();
    const bool submit=ImGui::InputTextMultiline("##prompt",prompt_,sizeof(prompt_),{-1,inputHeight},ImGuiInputTextFlags_EnterReturnsTrue);
    if(!prompt_[0]&&!ImGui::IsItemActive()){
        DrawLabel(ImGui::GetWindowDrawList(),{start.x+style.FramePadding.x,start.y},{start.x+w-style.FramePadding.x,start.y+h},
                  ModelReady()?T("바꿀 동작과 길이를 입력하세요","Describe the motion and duration"):mcp_.Enabled()?T("외부 에이전트 요청 작성","Draft a prompt to copy"):T("요청을 작성하고 모델 연결","Draft a request, then connect"),ImGui::GetColorU32(Quiet));
    }
    const float action=UiScale(91);
    if(!ModelReady()&&!assistantActive_){
        const bool connected=mcp_.Enabled();
        const auto buttonWidth=std::max(1.f,(w-style.ItemSpacing.x)*.5f);
        if(IconButton("##api-setup",Icon::Key,T("직접 키를 입력하거나 로컬 모델 선택","Use your own API key or a local model"),false,
              w>UiScale(194)?T("모델 연결","Connect"):nullptr,buttonWidth,connected?Button::Surface:Button::Accent))OpenConnections();
        ImGui::SameLine();
        if(connected){
            const bool valid=std::strspn(prompt_," \t\r\n")!=std::strlen(prompt_);
            ImGui::BeginDisabled(!valid);
            if(IconButton("##copy-request",Icon::Copy,T("외부 에이전트에 붙여넣을 요청 복사","Copy this prompt to your external assistant"),false,
                w>UiScale(194)?T("요청 복사","Copy"):nullptr,buttonWidth,Button::Accent)||(valid&&submit)){
                ImGui::SetClipboardText(prompt_);status_=T("외부 에이전트에 붙여넣으세요.","Paste this request into your MCP client.");
            }
            ImGui::EndDisabled();
        }else if(IconButton("##mcp-setup",Icon::Layers,T("외부 에이전트 연결","Connect an external assistant"),false,
                    w>UiScale(194)?"MCP":nullptr,buttonWidth,Button::Surface))OpenConnections(true);
        if(!connected&&submit)OpenConnections();
        ImGui::EndChild();return;
    }
    if(w>=UiScale(194)){
        const auto provider=Provider(connection_.provider).name;
        if(ImGui::SmallButton(provider))OpenConnections();
        Tip(T("모델 변경 · Ctrl+Enter로 보내기","Change model · Ctrl+Enter to send"));
        ImGui::SameLine(right-action);
    }
    else ImGui::SetCursorPosX(std::max(0.f,right-action));
    if(assistantActive_){
        if(IconButton("##stop",Icon::Close,T("작업 중지","Stop request"),false,T("중지","Stop"),action,Button::Surface)){
            CancelAssistant();status_=T("요청을 중지했습니다. 적용된 변경은 Ctrl+Z로 되돌릴 수 있습니다.","Request stopped. Press Ctrl+Z to undo edits.");
        }
    }else{
        const bool valid=std::strspn(prompt_," \t\r\n")!=std::strlen(prompt_);
        ImGui::BeginDisabled(!valid);
        const bool send=IconButton("##send",Icon::Send,T("요청 보내기  Ctrl+Enter","Send request  Ctrl+Enter"),
                                   false,T("보내기","Send"),action,valid?Button::Accent:Button::Surface);
        if(valid&&!Checking()&&(send||submit))SendPrompt();
        ImGui::EndDisabled();
    }
    ImGui::EndChild();
}
}

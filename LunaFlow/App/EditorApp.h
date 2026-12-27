#pragma once
#include "Rendering/RendererDX11.h"
#include "Rendering/ViewportInteraction.h"
#include "Core/Primitives.h"
#include "App/EditorSettings.h"
#include "Core/ProjectIO.h"
#include "Core/EditorCommands.h"
#include "Core/SceneExporter.h"
#include "Core/SceneAssembly.h"
#include "Core/Particles.h"
#include "AgentBridge/AgentSession.h"
#include "AgentBridge/EditPlan.h"
#include "AgentBridge/AgentProcess.h"
#include "AgentBridge/McpPipe.h"
#include "Core/MotionRetarget.h"
#include "Core/AutoRig.h"
#include "VfxAgent.h"
#include "HelpBot.h"
#include "TrackerProcess.h"
#include <windows.h>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace LunaFlow {
class EditorApp {
    friend struct EditorAppTestAccess;
public:
    EditorApp(HWND,ID3D11Device*,ID3D11DeviceContext*,const std::filesystem::path& shaders,const std::filesystem::path& preferences={},bool demo=false);
    void Frame(float deltaTime);
    void LoadModel(const std::filesystem::path&);
    void QueueFile(std::filesystem::path);
    void Screenshot(const std::filesystem::path& path) const { renderer_.SaveScreenshot(path); }
    bool Vsync() const { return settings_.vsync; }
    int FrameLimit() const { return settings_.frameLimit; }
    void SetLanguage(bool korean) { if(settings_.korean!=korean){settings_.korean=korean;helpBot_.ready=false;nameClip_=-1;status_.clear();} }
    void PumpMcp();
    void RequestClose() { closeRequested_=true; }
    bool Closing() const { return closeRequested_; }
    bool WantQuit() const { return quitRequested_; }
private:
    enum class Tool { Move, Rotate, Scale };
    enum class Target { Object, Joint, Effect };
    enum class LibraryTab { Motions, Effects, Asset };
    using Message=VfxAgentMessage;
    struct UndoState {
        int clip=0;
        AnimationClip value;
        std::shared_ptr<ModelAsset> scene;
        std::shared_ptr<std::vector<EffectData>> effects;
        int bone=-1;
        Target target=Target::Joint;
        int effect=-1;
        bool unsaved=true;
    };
    const char* T(const char* ko,const char* en) const {return settings_.korean?ko:en;}
    const char* ClipLabel(const AnimationClip&) const;
    const char* ShapeLabel(Primitive) const;
    void UseModel(ModelAsset);void LoadDefaultCharacter();
    void AddShape(Primitive);
    void OpenCharacter();void ImportMotion();void SaveMotion();void ExportBake();void ExportSkeleton();void ExportImage();
    void ProcessFile();
    void OpenProject(std::filesystem::path path={});bool SaveCurrentProject(bool saveAs=false,const std::filesystem::path& suggested={});void Dispatch(const std::string&,const Json& args=Json::object());
    void ExportCharacter();
    void ImportObject(std::filesystem::path path={});void AddSceneEffect(EffectType);void SelectEffect(int);void ExportUnity();void EffectInspector();
    void EffectLibrary();void AddParticlePreset();void GenerateVfx(const std::string&);void RememberEffectEdit();
    const char* EffectTypeLabel(EffectType) const;
    void SelectTarget(Target);void SelectNode(int);
    void MenuBar();void AddActions();void ExportActions();void ViewBar();
    void SceneTree();void Library();void Inspector();void Chat(float height);
    void SetReview(bool active);void ReviewView(float height);void ReviewShortcuts();
    const AnimationClip& DisplayClip() const;
    double DisplayTime() const;void SeekDisplay(double);void PlayPause();
    bool IsPlaying() const;void SelectReviewClip(int);
    void MoveKey(double time);
    void PreviewCheck(RigCheck,int object,const char* label);void FinishCheck(bool keep);
    void RigLibrary(int object);void SelectJoint(int bone);
    const char* JointLabel(int bone) const;
    bool MatchesJoint(int bone,const std::string& query) const;
    int JointPicker(const char* id,int current,int excludeObject=-1);
    bool Checking() const {return !check_.clip.tracks.empty();}
    void PickClip(int index);
    void Viewport(float height);void Timeline(float height);void Settings();
    float TimelineMinimumHeight(float width) const;
    bool EffectRange(float first,float span,float y,float row,double duration,int fps,bool over);
    void SendPrompt();void SavePreferences();
    bool SendAssistant(const std::string&,bool vfx=false);void PumpAssistant(float);void ExplainPlanError();void CancelAssistant();void AssistantProgress();
    void AddAssistantMessage(bool user,const std::string& text,const std::string& target);
    void ChatMessages(const std::vector<Message>&,const char* assistant);
    void VfxAgentChat(float);bool ModelReady() const;
    // In-app "LunaFlow 도우미": Assistant help agent with the bundled manual as offline fallback.
    void HelpBotWindow();void ToggleHelpBot();void NewHelpConversation();void PumpHelpBot(float deltaTime);
    bool AskHelpBot(const std::string&);void HandleHelpEvent(const Json&);void StopHelpBot();
    void AddLocalHelpAnswer(const std::string& question,const std::string& note={});
    Json HelpAppContext() const;
    void OpenConnections(bool mcp=false);void Connections();void ModelSetup();void McpSetup();
    void ClearConnectionDraft();void ClearAssistantHistory();
    Json DraftEdit(const std::string& prompt) const;
    void FocusEdit(const PlanFocus&);
    std::string SceneToken() const;
    Json McpTool(const Json& tool);
    void ReviewEdit();void DecideModel(bool accept);void DecideMcp(bool accept);void DisableMcp();
    void UnityGuide();
    void PickUnityProject();
    std::filesystem::path unityRoot_;
    std::string unityNotice_;
    bool unityProblem_=false,unityInstalled_=false,unityDeclared_=false;
    void DemoLimit();
    void MocapPanel();void StartMocap();void StopMocap();void PumpMocap(float deltaTime=0);
    // One-button webcam capture: open turns the camera on, record arms a countdown, each take is reviewed in place.
    void OpenMocap();bool MocapReady();void ArmMocapRecording();void UpdateMocapRecording(double now);
    void AddMocapTake(AnimationClip,bool review);void FinishMocapReview();void DiscardMocapTake();void CloseMocap();
    void MocapShortcuts();void MocapOverlay(XMFLOAT2 origin,XMFLOAT2 size);
    void NoteAssistantActivity(const std::string&);void AddAssistantReply(std::string);
    void FbxTools();void ImportFbxMotion(std::filesystem::path path={});void ProportionReportPanel();
    void AutoRigCharacter();void AutoRigNotice();void RepairCharacterSkin();
    void RequestSceneChange(std::function<void()>);void PendingChanges();
    void FrameAll();void FrameSelected();void ResetView();
    // Unity/Blender-style navigation: animated framing, axis views and keyboard shortcuts.
    enum ViewAxis { ViewFront, ViewBack, ViewRight, ViewLeft, ViewTop, ViewBottom };
    void SnapView(int axis);void ToggleOrthographic();void OrbitStep(float yaw,float pitch);
    void AnimateCamera(const PreviewCamera& to);void UpdateCameraTween(float deltaTime);void StopCameraTween();
    void LeaveAxisView(PreviewCamera&);void ViewOpposite();PreviewCamera CameraGoal() const;
    bool OrientationGizmo(XMFLOAT2 origin,XMFLOAT2 size,bool hovered);
    int OrientationGizmoHit(XMFLOAT2 origin,XMFLOAT2 size,XMFLOAT2 mouse) const;
    void ViewportOverlay(XMFLOAT2 origin,XMFLOAT2 size,bool hovered);
    std::string ViewName() const;
    void Shortcuts();void ShortcutHelp();
    void StepFrame(int frames);void JumpKey(int direction);void InsertKey();void DeleteSelectedKey();
    void DuplicateSelection();void DuplicateEffect();void DeleteEffect();
    std::vector<double> KeyTimes() const;
    void Try(const std::function<void()>&);
    std::filesystem::path Dialog(bool save,const wchar_t* filter,const wchar_t* extension,const wchar_t* filename=L"");
    void ReleaseDialogInput();
    AnimationClip& Clip() { return model_.clips.at(static_cast<size_t>(selectedClip_)); }
    void CommitPose(bool updateQuaternion=true);
    void CommitViewportPose(FXMMATRIX parent);
    void CommitScene(ModelAsset);
    void RememberEdit();void Undo();void Redo();void DuplicateClip();void SetTime(double);
    void PushUndo(UndoState,bool coalesceDrag=false);void ClearHistory();void StepHistory(bool redo);
    static void TrimHistory(std::vector<UndoState>&);
    void ManipulateViewport(XMFLOAT2 origin,XMFLOAT2 size,bool hovered);
    void DrawGizmo(XMFLOAT2 origin,XMFLOAT2 size);
    void StartJointDrag(XMFLOAT2 mouse,int axis);
    HWND window_;
    const bool demo_;
    std::wstring windowTitle_;
    RendererDX11 renderer_;
    PreviewCamera camera_;
    RenderOptions options_;
    EditorSettings settings_;
    std::filesystem::path settingsPath_;
    std::filesystem::path projectPath_;
    std::filesystem::path queuedFile_,importPath_;
    bool fileQueued_=false;
    ModelAsset model_;
    struct CheckPreview {
        AnimationClip clip;
        RigCheck type=RigCheck::Arms;
        double time=0;
        bool playing=true;
        int object=-1;
        int previousBone=-1;
        double previousKey=-1;
        bool previousHandle=false;
        Target previousTarget=Target::Joint;
        Tool previousTool=Tool::Rotate;
    } check_;
    bool handleVisible_=true;
    char boneFilter_[128]{};
    bool focusSceneSearch_=false;
    int sceneMatch_=0;
    Pose pose_;
    int selectedClip_=0,selectedBone_=0;
    Target target_=Target::Joint;
    // Playback view owns its transport and camera. It never edits project
    // keys, the creator's framing, or their selection in the scene tree.
    struct Review {
        bool active=false,playing=false,loop=true,studio=true,effects=true;
        bool autoOrtho=false;
        int clip=0,axis=-1;
        double time=0;
        PreviewCamera editCamera;
    } review_;
    struct KeyDrag {
        int clip=-1,bone=-1;
        double from=-1,time=0;
        bool moving=false;
        uint64_t revision=0;
    } keyDrag_;
    struct EffectRangeDrag {
        enum Part { None, Start, End, Body } part=None;
        int effect=-1;
        double start=0,end=0,anchor=0;
        bool moving=false;
        std::string id,clipId;
    } rangeDrag_;
    LibraryTab libraryTab_=LibraryTab::Motions;
    bool selectViewTab_=true,selectLibraryTab_=true;
    double time_=0;
    bool playing_=false,loop_=true,bindPose_=false,dirty_=false;
    bool orbiting_=false,panning_=false,draggingBone_=false,dragRecorded_=false,zooming_=false;
    int orbitButton_=1;
    int viewAxis_=-1;
    bool autoOrtho_=false,showShortcuts_=false;
    PreviewCamera tweenFrom_,tweenTo_;
    float tween_=1,flySpeedNotice_=0;
    unsigned undoDragId_=0;
    bool navGizmoHot_=false,navGizmoDragged_=false,keyboardNav_=false;
    int navGizmoPressed_=-1,navGizmoHoverIndex_=-1;
    float navGizmoHoverTime_=0;
    XMFLOAT2 navGizmoPressPos_{},viewportOrigin_{},viewportSize_{};
    bool showSettings_=false,showChat_=true,showShortChat_=false,showInspector_=true,chatScroll_=false;
    bool& ChatVisible();
    bool showCurves_=true;
    int curveChannel_=0;
    bool curveAxes_[3]={true,true,true};
    void Curves(float height);
    bool revealSelected_=true;
    bool gizmoWasUsing_=false,worldSpace_=false;
    bool closeRequested_=false,quitRequested_=false;
    std::function<void()> pendingSceneChange_;
    int selectedEffect_=-1,attachmentTarget_=0;
    Tool tool_=Tool::Rotate;
    float unitsToMeters_=1;
    Transform edit_,dragStart_;
    XMFLOAT3 editAngles_{},dragWorldOrigin_{};
    XMFLOAT2 dragMouse_{},dragDelta_{};
    XMFLOAT4X4 dragParent_{};
    int dragAxis_=-1,editBone_=-1,editClip_=-1,primitiveCount_=0;
    double editTime_=-1;
    std::vector<UndoState> undo_,redo_;
    std::vector<Message> messages_;
    AgentSession agent_;
    AgentProcess assistant_;
    ModelConnection connection_;
    std::string sceneSession_,assistantSource_="Assistant";
    struct ConnectionDraft {
        bool show=false,mcp=false,remember=false,replaceKey=false;
        ProviderId provider=ProviderId::OpenAI;
        int port=443;
        char model[201]{},key[1025]{};
        std::string hint,query;
        std::vector<std::string> models;
    } draft_;
    AgentProcess discovery_;
    McpPipe mcp_;
    struct EditReview {
        std::string id,state,token,detail;
        Json request,proposal;
        bool Pending()const{return state=="pending_review";}
    } mcpReview_,modelReview_;
    bool showUnityGuide_=false;
    EditPlan editPlan_;
    Json assistantRequest_;
    bool assistantActive_=false,assistantUndoCaptured_=false;
    float assistantStepTime_=0,assistantElapsed_=0,assistantThought_=-1;
    std::vector<std::string> assistantActivity_;
    bool assistantVfx_=false;
    VfxAgentState vfxAgent_;
    HelpBotState helpBot_;
    AgentProcess helpProcess_;
    bool hasMocap_=false;
    Mocap::EditorState mocap_;
    bool showFbxImport_=false,showRetarget_=false,hasProportionReport_=false;
    std::shared_ptr<ModelAsset> motionSource_;
    int sourceMotion_=0;
    ProportionSettings proportionSettings_;
    ProportionReport proportionReport_;
    std::string proportionReportClipId_;
    uint64_t proportionReportRevision_=0;
    char prompt_[4096]{};
    int particlePreset_=0;
    int vfxMode_=-1; // -1 = choose on first draw, 0 = Assistant agent, 1 = local rules
    float vfxGalleryHeight_=0;
    char pickerFilter_[128]{};
    int pickerMatch_=0;
    char clipName_[256]{};
    int nameClip_=-1;
    double durationDraft_=3,selectedKeyTime_=-1,keyTimeDraft_=0;
    std::string status_;
    bool error_=false;
};
}

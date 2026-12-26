#include "App/EditorApp.h"
#include "App/UiKit.h"
#include "imgui_internal.h"
#include <algorithm>
#include <cmath>

namespace LunaFlow {
const AnimationClip& EditorApp::DisplayClip() const {
    if(Checking())return check_.clip;
    const int clip=review_.active?review_.clip:selectedClip_;
    return model_.clips.at(static_cast<size_t>(clip));
}

double EditorApp::DisplayTime() const {
    return review_.active?review_.time:Checking()?check_.time:time_;
}

bool EditorApp::IsPlaying() const {
    return review_.active?review_.playing:Checking()?check_.playing:playing_;
}

void EditorApp::SeekDisplay(double time) {
    const double t=std::clamp(time,0.,PlaybackDuration(DisplayClip()));
    if(review_.active){review_.time=t;review_.playing=false;}
    else if(Checking()){check_.time=t;check_.playing=false;}
    else SetTime(t);
}

void EditorApp::PlayPause() {
    if(!IsPlaying()&&DisplayTime()>=PlaybackDuration(DisplayClip()))SeekDisplay(0);
    if(review_.active)review_.playing=!review_.playing;
    else if(Checking())check_.playing=!check_.playing;
    else{bindPose_=false;playing_=!playing_;}
}

void EditorApp::SetReview(bool active) {
    if(review_.active==active||mocap_.active)return;
    orbiting_=panning_=zooming_=draggingBone_=dragRecorded_=gizmoWasUsing_=false;
    navGizmoHot_=navGizmoDragged_=false;navGizmoPressed_=-1;keyDrag_={};rangeDrag_={};
    selectViewTab_=true;
    if(active){
        StopCameraTween();
        review_.editCamera=camera_;
        review_.axis=viewAxis_;review_.autoOrtho=autoOrtho_;
        review_.clip=selectedClip_;review_.time=DisplayTime();
        review_.studio=options_.studio;review_.effects=true;
        review_.loop=Checking()||Clip().loop;
        review_.playing=Checking()||!Clip().tracks.empty()||!model_.effects.empty();
        if(review_.time>=PlaybackDuration(DisplayClip()))review_.time=0;
        review_.active=true;
    }else{
        camera_=review_.editCamera;viewAxis_=review_.axis;autoOrtho_=review_.autoOrtho;tween_=1;
        review_.active=false;
        editBone_=-1;
        // Restore the editor's transport, including a paused rig check.
        pose_=EvaluatePose(model_.skeleton,bindPose_&&!Checking()?nullptr:&DisplayClip(),DisplayTime());
    }
}

void EditorApp::SelectReviewClip(int index) {
    if(!review_.active||Checking()||index<0||index>=static_cast<int>(model_.clips.size()))return;
    review_.clip=index;review_.time=0;review_.loop=DisplayClip().loop;review_.playing=true;
}

void EditorApp::ReviewView(float height) {
    const float gap=ImGui::GetStyle().ItemSpacing.y;
    const float transport=std::min(height*.42f,2*ImGui::GetFrameHeightWithSpacing()+UiScale(12));
    pose_=EvaluatePose(model_.skeleton,&DisplayClip(),DisplayTime());
    Viewport(std::max(1.f,height-transport-gap));
    Timeline(transport);
}

void EditorApp::ReviewShortcuts() {
    const auto& io=ImGui::GetIO();
    if(ImGui::IsKeyPressed(ImGuiKey_Escape,false)){SetReview(false);return;}
    if(io.KeyCtrl){
        if(ImGui::IsKeyPressed(ImGuiKey_S,false))SaveCurrentProject(io.KeyShift);
        return;
    }
    if(!orbiting_&&ImGui::IsKeyPressed(ImGuiKey_F,false))FrameAll();
    if(keyboardNav_||io.KeyAlt)return;
    if(ImGui::IsKeyPressed(ImGuiKey_Space,false))PlayPause();
    const int step=ImGui::IsKeyPressed(ImGuiKey_RightArrow)-ImGui::IsKeyPressed(ImGuiKey_LeftArrow);
    if(step){
        const double fps=std::max(1,settings_.timelineFps);
        SeekDisplay((std::round(DisplayTime()*fps)+step)/fps);
        ImGui::NavMoveRequestCancel();
    }
    if(ImGui::IsKeyPressed(ImGuiKey_Home,false))SeekDisplay(0);
    if(ImGui::IsKeyPressed(ImGuiKey_End,false))SeekDisplay(PlaybackDuration(DisplayClip()));
}
}

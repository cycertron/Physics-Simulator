#pragma once
#include "imgui.h"

inline void ApplyDarkTheme(float scale = 1.220f) {
    ImGuiStyle& style = ImGui::GetStyle();

    // Slightly increase all sizes globally
    style.ScaleAllSizes(scale);

    // Font Scaling
    ImGuiIO& io = ImGui::GetIO();
    io.FontGlobalScale = scale;

    // Adjust spacings and paddings for smoother layout
    style.ItemSpacing = ImVec2(12.0f * scale, 8.0f * scale);       // Space between widgets
    style.ItemInnerSpacing = ImVec2(8.0f * scale, 6.0f * scale);   // Space inside composite widgets
    style.FramePadding = ImVec2(8.0f * scale, 5.0f * scale);       // Padding inside buttons/inputs
    style.IndentSpacing = 20.0f * scale;                           // TreeNode indentation
    style.WindowPadding = ImVec2(10.0f * scale, 10.0f * scale);    // Padding inside windows

    // Rounding adjustments
    style.WindowRounding = 8.0f * scale;
    style.FrameRounding = 10.0f * scale;
    style.GrabRounding = 5.0f * scale;
    style.ScrollbarRounding = 7.0f * scale;

    // Dark Color Theme
    ImVec4* colors = style.Colors;
    colors[ImGuiCol_Text] = ImVec4(0.85f, 0.87f, 0.90f, 1.00f);
    colors[ImGuiCol_TextDisabled] = ImVec4(0.50f, 0.55f, 0.60f, 1.00f);
    colors[ImGuiCol_WindowBg] = ImVec4(0.06f, 0.07f, 0.08f, 1.00f);
    colors[ImGuiCol_ChildBg] = ImVec4(0.08f, 0.09f, 0.10f, 1.00f);
    colors[ImGuiCol_Border] = ImVec4(0.28f, 0.28f, 0.35f, 0.60f);
    colors[ImGuiCol_FrameBg] = ImVec4(0.18f, 0.20f, 0.23f, 1.00f);
    colors[ImGuiCol_FrameBgHovered] = ImVec4(0.25f, 0.28f, 0.33f, 1.00f);
    colors[ImGuiCol_FrameBgActive] = ImVec4(0.28f, 0.31f, 0.37f, 1.00f);
    colors[ImGuiCol_TitleBg] = ImVec4(0.12f, 0.14f, 0.17f, 1.00f);
    colors[ImGuiCol_TitleBgActive] = ImVec4(0.16f, 0.18f, 0.22f, 1.00f);
    colors[ImGuiCol_CheckMark] = ImVec4(0.35f, 0.75f, 0.55f, 1.00f);
    colors[ImGuiCol_SliderGrab] = ImVec4(0.35f, 0.60f, 0.80f, 1.00f);
    colors[ImGuiCol_SliderGrabActive] = ImVec4(0.45f, 0.70f, 0.90f, 1.00f);
    colors[ImGuiCol_Button] = ImVec4(0.20f, 0.25f, 0.30f, 1.00f);
    colors[ImGuiCol_ButtonHovered] = ImVec4(0.30f, 0.35f, 0.40f, 1.00f);
    colors[ImGuiCol_ButtonActive] = ImVec4(0.25f, 0.30f, 0.35f, 1.00f);
    colors[ImGuiCol_Separator] = ImVec4(0.20f, 0.25f, 0.30f, 1.00f);
}

#include "SaveSelectionScreen.h"

#include <algorithm>
#include <utility>

#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl2.h>

SaveSelectionScreen::SaveSelectionScreen(
    std::filesystem::path save_directory,
    OnSaveSelected on_save_selected,
    OnSaveSelected on_editor_selected)
    : m_on_save_selected(std::move(on_save_selected)),
      m_on_editor_selected(std::move(on_editor_selected))
{
    for (const auto &entry : std::filesystem::directory_iterator(save_directory))
    {
        if (entry.is_regular_file() && entry.path().extension() == ".gamedat")
        {
            m_save_files.push_back(entry.path());
        }
    }

    std::sort(m_save_files.begin(), m_save_files.end());
}

void SaveSelectionScreen::update(float)
{
}

void SaveSelectionScreen::handleEvent(const SDL_Event &event)
{
    ImGui_ImplSDL2_ProcessEvent(&event);
}

void SaveSelectionScreen::draw(Renderer &window)
{
    window.m_view = window.getDefaultView();

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL2_NewFrame();
    ImGui::NewFrame();

    ImGuiIO &io = ImGui::GetIO();
    ImGui::SetNextWindowPos(
        ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f),
        ImGuiCond_Always,
        ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(480.f, 400.f), ImGuiCond_Always);

    if (ImGui::Begin("Select Save File", nullptr, ImGuiWindowFlags_NoCollapse))
    {
        ImGui::TextUnformatted("Choose a save file to load.");
        if (m_save_files.empty())
        {
            ImGui::TextUnformatted("No .gamedat files found in WorldState.");
        }
        else if (ImGui::BeginListBox("Save Files", ImVec2(-1.f, 260.f)))
        {
            for (std::size_t i = 0; i < m_save_files.size(); ++i)
            {
                const std::string filename = m_save_files[i].filename().string();
                const bool selected = m_selected_save == i;
                if (ImGui::Selectable(filename.c_str(), selected))
                {
                    m_selected_save = i;
                }
                if (selected)
                {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndListBox();
        }

        if (m_selected_save && ImGui::Button("Load Save"))
        {
            m_on_save_selected(m_save_files.at(*m_selected_save));
        }
        ImGui::SameLine();
        if (m_selected_save && ImGui::Button("Edit Save"))
        {
            m_on_editor_selected(m_save_files.at(*m_selected_save));
        }
        if (m_selected_save && ImGui::Button("New Map"))
        {
            m_on_editor_selected({});
        }
    }
    ImGui::End();

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    window.drawAll();
}

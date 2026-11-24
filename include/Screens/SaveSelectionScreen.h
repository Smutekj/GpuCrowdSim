#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <vector>

#include "Screen.h"

class SaveSelectionScreen : public Screen
{
public:
    using OnSaveSelected = std::function<void(const std::filesystem::path &)>;

    SaveSelectionScreen(std::filesystem::path save_directory,
                            OnSaveSelected on_save_selected,
                            OnSaveSelected on_editor_selected
                        );

    void update(float dt) final;
    void handleEvent(const SDL_Event &event) final;
    void draw(Renderer &window) final;

private:
    std::vector<std::filesystem::path> m_save_files;
    std::optional<std::size_t> m_selected_save;
    OnSaveSelected m_on_save_selected;
    OnSaveSelected m_on_editor_selected;
};

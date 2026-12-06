#pragma once
#include <modules/gui/namespace.hpp>
#include <functional.hpp>
#include <functional>
#include <memory>
#include "base-component.hpp"

namespace reverb::ui {
    class MenuTab;
    /// @brief Button component to execute an action when pressed.
    class ButtonComponent : public Component {
    public:
        explicit ButtonComponent(std::string title);
        ~ButtonComponent() override;

        void onUpdate() override {}

        /// @brief Set a callback function to be called when the component value changes.
        ButtonComponent* callback(Function<void()>&& func);

        /// @brief Attach a settings page without adding a toggle state to this row.
        void addOptions(FunctionRef<void(MenuTab*)> options);
        [[nodiscard]] MenuTab* getOptions() const;
        ButtonComponent* setOptionsIndicator(bool visible);
        [[nodiscard]] bool hasOptionsIndicator() const;

        [[nodiscard]] std::string const& getId() const override;

        [[nodiscard]] std::string const& getTitle() const override;

        ButtonComponent* setDescription(std::string description) override;

        ButtonComponent* setDescription();

        /// @brief Allows to set keybinds for the button.
        ButtonComponent* handleKeybinds();

        [[nodiscard]] bool hasKeybind() const;

        void triggerCallback();

    private:
        std::string m_title;
        Function<void()> m_callback;
        std::shared_ptr<MenuTab> m_options = nullptr;
        bool m_hasKeybind = false;
        bool m_showOptionsIndicator = true;
    };
}

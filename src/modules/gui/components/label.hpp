#pragma once
#include <modules/gui/namespace.hpp>
#include "base-component.hpp"

namespace reverb::ui {
    /// @brief Simple label component, that displays a title.
    class LabelComponent : public Component {
    public:
        explicit LabelComponent(std::string title);

        void onUpdate() override {}

        void setText(std::string text);

        [[nodiscard]] std::string const& getId() const override;

        [[nodiscard]] std::string const& getTitle() const override;

        LabelComponent* setDescription(std::string description) override;

    private:
        std::string m_id;
        std::string m_title;
    };
}

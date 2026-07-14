#pragma once

#include "framework.h"

/// Example app that shows the ImGui demo window and a markdown test window.
class DemoApp : public App {
public:
    std::string title() const override { return "Skeleton Demo"; }
    void render() override;
};

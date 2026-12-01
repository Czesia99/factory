#include <stdio.h>
#ifndef UHC_TOSTRING_DEFINED
#define UHC_TOSTRING_DEFINED
template<typename T> inline const char* uhc_tostring(const T&) { return "[object]"; }
#endif
#line 1 "src/TestScene2.uhh"
#pragma once

#include <mvel/Scene.hpp>

namespace factory {

    using namespace mvel;

    class TestScene2 : public Scene {
        public:
            void onEnter() override;
            void onExit() override;
            void onSetup() override;
            void onUpdate(float dt) override;
    };
};

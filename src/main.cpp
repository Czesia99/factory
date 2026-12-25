#include <iostream>
#include <exception>
#include <cstdlib>

#include <mvel/MvelEngine.hpp>
#include "TestScene.hpp"
#include "Clouds.hpp"

#include <mvel/Material.hpp>
#include <mvel/MaterialPacking.hpp>
#include <cstring>

using namespace mvel;

int main()
{
    MvelEngine &app = MvelEngine::get();

    app.addScene("testscene", new factory::TestScene());
    app.addScene("clouds", new factory::Clouds());
    app.drawScene("clouds");

    try {
        app.run();
    } catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}

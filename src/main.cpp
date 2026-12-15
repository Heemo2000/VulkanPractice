#include <SDL3/SDL_main.h>
//#include "Application.h"
#include "ParticleSystemTest.h"

int main(int argc, char* argv[])
{
    
    /*Application app(1280u, 720u);

    if (app.Initialize())
    {
        if (app.LoadData())
        {
            app.Run();
        }
    }
    app.Shutdown();*/
    
    ParticleSystemTest test(1280u, 720u);

    if (test.Initialize())
    {
        test.Run();
    }

    test.Shutdown();


    return 0;
}
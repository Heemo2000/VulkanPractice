#include <SDL3/SDL_main.h>
#include "Application.h"

int main(int argc, char* argv[])
{
    
    Application app(1280u, 720u);

    if (app.Initialize())
    {
        if (app.LoadData())
        {
            app.Run();
        }
    }
    app.Shutdown();
    


    return 0;
}
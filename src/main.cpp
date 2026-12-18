#ifndef DEFAULT_MODULE
#define DEFAULT_MODULE "modules/example"
#endif

extern "C" void gameLoop(const char *);

int main()
{
	gameLoop(DEFAULT_MODULE);
	return 0;
}

#ifdef _WIN32
// I HATE WINDOWS, THIS IS THE OS FOR THE DEVIL, ONLY THE DEVIL MAKES THEIR OPERATING SYSTEM THIS BAD
#include <windows.h> // EVIL EVIL EVIL, KILL ME
int WINAPI WinMain(
    HINSTANCE hInstance,
    HINSTANCE hPrevInstance,
    LPSTR lpCmdLine,
    int nCmdShow
)
{
    return main();
}
#endif

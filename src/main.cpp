#include "Application.h"
#include "Utils/RandomTools.h"

int main(int argc, char *argv[])
{
    {
        Application app(1500, 1000);
        app.run();
    }

    return 0;
}

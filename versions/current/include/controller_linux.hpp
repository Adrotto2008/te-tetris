#pragma once

#ifdef __linux__

#include <linux/joystick.h>

class Controller {

private:
    int fd = -1;
    js_event e{};

    bool buttons[32] = {false};
    int axes[32] = {0};

public:

    bool init();
    void update();

    bool buttonPressed(int id);
    int axisValue(int id);

};

#endif
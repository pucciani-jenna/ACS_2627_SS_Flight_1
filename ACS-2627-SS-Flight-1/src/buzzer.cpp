#include "buzzer.h"

#include <Entropy.h>
#include <NonBlockingRtttl.h>

// const char *tungSahur =
//     "tungSahur:d=4,o=5,b=120:8g7,8d7,8a#6,8g6,8a#6,8d7,8g7,8p,8g7,8g7,8f#7,8g7,8g7";

const char *superMarioIntro =
    "MarioIntro:d=8,o=5,b=200:e6,e6,p,e6,p,c6,e6,4p,4g6,4p";

const char *footballFanfare =
    "Football:d=8,o=5,b=144:c6,p,g5,c6,e6,4g6,p,f6,e6,d6,4c6";

void setupBuzzer() {
    const char *const melodies[] = {
        superMarioIntro,
        footballFanfare,
        // tungSahur,
    };

    Entropy.Initialize();
    const uint32_t count = sizeof(melodies) / sizeof(melodies[0]);
    const uint32_t selected = Entropy.random(count);

    pinMode(BUZZER_PIN, OUTPUT);
    digitalWrite(BUZZER_PIN, LOW);
    rtttl::begin(BUZZER_PIN, melodies[selected]);

    if (Serial) {
        Serial.print("Startup melody: ");
        Serial.println(selected == 0 ? "Mario intro" : "Football fanfare");
    }
}

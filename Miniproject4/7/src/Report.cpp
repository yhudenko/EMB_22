#include "Report.h"
#include <math.h>
#include <stdio.h>
#include "Format.h"

void formatStatus(char* buf, size_t size, const DateTime& dt, const EnvData& env)
{
    const int n = snprintf(buf, size, "%02u:%02u:%02u %s %02u.%02u.%04u", dt.hour, dt.minute, dt.second, dt.weekdayName(), dt.day, dt.month, dt.year);
    if (n < 0 || (size_t)n >= size) {
        return;
    }

    if (env.valid) {
        char t[8];
        formatTemperature(t, sizeof t, env.temperature);
        if (env.hasHumidity) {
            snprintf(buf + n, size - n, " | T=%s C | H=%d %% | P=%d hPa", t, (int)lroundf(env.humidity), (int)lroundf(env.pressure));
        }
        else {
            snprintf(buf + n, size - n, " | T=%s C | H=-- | P=%d hPa", t, (int)lroundf(env.pressure));
        }
    }
    else {
        snprintf(buf + n, size - n, " | T=-- | H=-- | P=--");
    }
}

#include "core/clock_util.h"

time_t clockNow() {
#ifdef CLOCK_FORCE_UNSET
  return 0;
#else
  time_t t = time(nullptr);
  return t > 1700000000 ? t : 0;
#endif
}

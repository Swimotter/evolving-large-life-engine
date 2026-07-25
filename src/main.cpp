#include "core/log.h"

int main()
{
  elle::core::log_init();

  LOG_INFO("test");

  elle::core::log_close();

  return 0;
}

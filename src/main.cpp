#include "core/log.hpp"

int main()
{
  elle::core::log_init();

  LOG_INFO("test", 1);

  elle::core::log_close();

  return 0;
}

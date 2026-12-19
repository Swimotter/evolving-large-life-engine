#include "core/log.hpp"

int main()
{
  elle::core::log_init();

  LOG_INFO("ELLE %s", ENGINE_VERSION);

  elle::core::log_close();

  return 0;
}

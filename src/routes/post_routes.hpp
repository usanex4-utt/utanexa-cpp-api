#pragma once

#include <httplib.h>

namespace routes {

void registerPostRoutes(httplib::Server& server);

} // namespace routes

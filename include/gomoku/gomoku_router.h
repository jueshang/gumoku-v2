#pragma once
#include "router/Router.h"
#include "gomoku/gomoku_service.h"
#include <memory>

namespace http::gomoku {

std::shared_ptr<http::router::Router> buildGomokuRouter(GomokuService* svc);

} // namespace http::gomoku

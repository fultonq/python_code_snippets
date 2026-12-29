#pragma once

#include "train/ports/i_catalog_service.hpp"

struct Tcl_Interp;

namespace train::presentation {

/// SRP: Tcl command registration only. Depends on ICatalogService (DIP/ISP),
/// never on SQLite or seeders.
int RegisterCatalogCommands(Tcl_Interp* interp, ports::ICatalogService* catalog);

}  // namespace train::presentation

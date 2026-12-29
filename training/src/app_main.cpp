#include "train/app/composition_root.hpp"
#include "train/presentation/tcl_bridge.hpp"

#include <tk.h>

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

namespace {

std::filesystem::path resolve_script() {
  const char* env = std::getenv("TRAIN_APP_TCL");
  if (env && *env) {
    return env;
  }
  return "training/tcl/app.tcl";
}

}  // namespace

int main(int argc, char** argv) {
  std::filesystem::path db_path = "training/data/training.db";
  if (argc > 1) {
    db_path = argv[1];
  }

  try {
    if (!std::filesystem::exists(db_path)) {
      std::cerr << "database missing: " << db_path
                << " (run train_seed first)\n";
      return 1;
    }

    train::app::CompositionRoot root(db_path.string());

    Tcl_FindExecutable(argv[0]);
    Tcl_Interp* interp = Tcl_CreateInterp();
    if (Tcl_Init(interp) != TCL_OK) {
      std::cerr << Tcl_GetStringResult(interp) << '\n';
      return 1;
    }
    if (Tk_Init(interp) != TCL_OK) {
      std::cerr << Tcl_GetStringResult(interp) << '\n';
      return 1;
    }

    train::presentation::RegisterCatalogCommands(interp, &root.catalog());

    const auto script = resolve_script();
    if (Tcl_EvalFile(interp, script.string().c_str()) != TCL_OK) {
      std::cerr << Tcl_GetStringResult(interp) << '\n';
      return 1;
    }

    Tk_MainLoop();
    Tcl_DeleteInterp(interp);
    return 0;
  } catch (const std::exception& ex) {
    std::cerr << "fatal: " << ex.what() << '\n';
    return 1;
  }
}

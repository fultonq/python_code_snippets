#include "train/presentation/tcl_bridge.hpp"

#include "train/infra/date_format.hpp"

#include <tcl.h>

#include <iomanip>
#include <sstream>

namespace train::presentation {
namespace {

ports::ICatalogService* g_catalog = nullptr;

std::string iso(domain::Days d) { return infra::iso_from_days(d); }

std::string money_str(const domain::Money& m) {
  std::ostringstream oss;
  oss << (m.cents / 100) << '.' << std::setw(2) << std::setfill('0')
      << (m.cents % 100) << ' ' << m.currency;
  return oss.str();
}

int CmdInventory(ClientData, Tcl_Interp* interp, int objc,
                 Tcl_Obj* const objv[]) {
  if (objc != 1) {
    Tcl_WrongNumArgs(interp, 1, objv, nullptr);
    return TCL_ERROR;
  }
  auto inv = g_catalog->inventory();
  if (!inv) {
    Tcl_SetObjResult(interp, Tcl_NewStringObj(inv.error().message.c_str(), -1));
    return TCL_ERROR;
  }
  Tcl_Obj* dict = Tcl_NewDictObj();
  auto put = [&](const char* key, int value) {
    Tcl_DictObjPut(interp, dict, Tcl_NewStringObj(key, -1),
                   Tcl_NewIntObj(value));
  };
  put("locations", inv->locations);
  put("instructors", inv->instructors);
  put("courses", inv->courses);
  put("course_modules", inv->course_modules);
  put("course_offerings", inv->course_offerings);
  put("teaching_assignments", inv->teaching_assignments);
  put("students", inv->students);
  put("enrollments", inv->enrollments);
  put("certificates", inv->certificates);
  put("attendance", inv->attendance);
  put("assessment_results", inv->assessment_results);
  put("payments", inv->payments);
  put("primary_total", inv->primary_total());
  auto active = g_catalog->active_students();
  auto former = g_catalog->former_students();
  put("students_active", active.value_or(0));
  put("students_former", former.value_or(0));
  Tcl_SetObjResult(interp, dict);
  return TCL_OK;
}

int CmdCourses(ClientData, Tcl_Interp* interp, int objc,
               Tcl_Obj* const objv[]) {
  if (objc != 1) {
    Tcl_WrongNumArgs(interp, 1, objv, nullptr);
    return TCL_ERROR;
  }
  auto courses = g_catalog->list_courses();
  if (!courses) {
    Tcl_SetObjResult(
        interp, Tcl_NewStringObj(courses.error().message.c_str(), -1));
    return TCL_ERROR;
  }
  Tcl_Obj* list = Tcl_NewListObj(0, nullptr);
  for (const auto& c : *courses) {
    Tcl_Obj* row = Tcl_NewDictObj();
    Tcl_DictObjPut(interp, row, Tcl_NewStringObj("code", -1),
                   Tcl_NewStringObj(c.code.c_str(), -1));
    Tcl_DictObjPut(interp, row, Tcl_NewStringObj("title", -1),
                   Tcl_NewStringObj(c.title.c_str(), -1));
    Tcl_DictObjPut(interp, row, Tcl_NewStringObj("duration_hours", -1),
                   Tcl_NewIntObj(c.duration_hours));
    Tcl_DictObjPut(interp, row, Tcl_NewStringObj("price", -1),
                   Tcl_NewStringObj(money_str(c.price).c_str(), -1));
    Tcl_DictObjPut(interp, row, Tcl_NewStringObj("format", -1),
                   Tcl_NewStringObj(c.format.c_str(), -1));
    Tcl_ListObjAppendElement(interp, list, row);
  }
  Tcl_SetObjResult(interp, list);
  return TCL_OK;
}

int CmdCourseDetail(ClientData, Tcl_Interp* interp, int objc,
                    Tcl_Obj* const objv[]) {
  if (objc != 2) {
    Tcl_WrongNumArgs(interp, 1, objv, "code");
    return TCL_ERROR;
  }
  const char* code = Tcl_GetString(objv[1]);
  auto course = g_catalog->course_detail(code);
  if (!course) {
    Tcl_SetObjResult(
        interp, Tcl_NewStringObj(course.error().message.c_str(), -1));
    return TCL_ERROR;
  }
  Tcl_Obj* dict = Tcl_NewDictObj();
  auto put_s = [&](const char* k, const std::string& v) {
    Tcl_DictObjPut(interp, dict, Tcl_NewStringObj(k, -1),
                   Tcl_NewStringObj(v.c_str(), -1));
  };
  auto put_i = [&](const char* k, int v) {
    Tcl_DictObjPut(interp, dict, Tcl_NewStringObj(k, -1), Tcl_NewIntObj(v));
  };
  put_s("code", course->code);
  put_s("title", course->title);
  put_s("description", course->description);
  put_s("format", course->format);
  put_i("duration_hours", course->duration_hours);
  put_s("price", money_str(course->price));
  put_s("prerequisites", course->prerequisites);
  put_s("objectives", course->objectives);
  put_i("max_students", course->max_students);
  Tcl_SetObjResult(interp, dict);
  return TCL_OK;
}

int CmdModules(ClientData, Tcl_Interp* interp, int objc,
               Tcl_Obj* const objv[]) {
  if (objc != 2) {
    Tcl_WrongNumArgs(interp, 1, objv, "code");
    return TCL_ERROR;
  }
  auto modules = g_catalog->course_modules(Tcl_GetString(objv[1]));
  if (!modules) {
    Tcl_SetObjResult(
        interp, Tcl_NewStringObj(modules.error().message.c_str(), -1));
    return TCL_ERROR;
  }
  Tcl_Obj* list = Tcl_NewListObj(0, nullptr);
  for (const auto& m : *modules) {
    Tcl_Obj* row = Tcl_NewDictObj();
    Tcl_DictObjPut(interp, row, Tcl_NewStringObj("code", -1),
                   Tcl_NewStringObj(m.code.c_str(), -1));
    Tcl_DictObjPut(interp, row, Tcl_NewStringObj("title", -1),
                   Tcl_NewStringObj(m.title.c_str(), -1));
    Tcl_DictObjPut(interp, row, Tcl_NewStringObj("summary", -1),
                   Tcl_NewStringObj(m.summary.c_str(), -1));
    Tcl_DictObjPut(interp, row, Tcl_NewStringObj("sequence", -1),
                   Tcl_NewIntObj(m.sequence));
    Tcl_DictObjPut(interp, row, Tcl_NewStringObj("hours", -1),
                   Tcl_NewIntObj(m.hours));
    Tcl_ListObjAppendElement(interp, list, row);
  }
  Tcl_SetObjResult(interp, list);
  return TCL_OK;
}

int CmdOfferings(ClientData, Tcl_Interp* interp, int objc,
                 Tcl_Obj* const objv[]) {
  if (objc != 2) {
    Tcl_WrongNumArgs(interp, 1, objv, "code");
    return TCL_ERROR;
  }
  auto offerings = g_catalog->course_offerings(Tcl_GetString(objv[1]));
  if (!offerings) {
    Tcl_SetObjResult(
        interp, Tcl_NewStringObj(offerings.error().message.c_str(), -1));
    return TCL_ERROR;
  }
  Tcl_Obj* list = Tcl_NewListObj(0, nullptr);
  for (const auto& o : *offerings) {
    Tcl_Obj* row = Tcl_NewDictObj();
    Tcl_DictObjPut(interp, row, Tcl_NewStringObj("id", -1),
                   Tcl_NewWideIntObj(o.id));
    Tcl_DictObjPut(interp, row, Tcl_NewStringObj("start", -1),
                   Tcl_NewStringObj(iso(o.start).c_str(), -1));
    Tcl_DictObjPut(interp, row, Tcl_NewStringObj("end", -1),
                   Tcl_NewStringObj(iso(o.end).c_str(), -1));
    Tcl_DictObjPut(interp, row, Tcl_NewStringObj("enroll_open", -1),
                   Tcl_NewStringObj(iso(o.enroll_open).c_str(), -1));
    Tcl_DictObjPut(interp, row, Tcl_NewStringObj("enroll_close", -1),
                   Tcl_NewStringObj(iso(o.enroll_close).c_str(), -1));
    Tcl_DictObjPut(interp, row, Tcl_NewStringObj("seats_remaining", -1),
                   Tcl_NewIntObj(o.seats_remaining));
    if (o.price_override) {
      Tcl_DictObjPut(interp, row, Tcl_NewStringObj("price_override", -1),
                     Tcl_NewStringObj(money_str(*o.price_override).c_str(), -1));
    }
    Tcl_ListObjAppendElement(interp, list, row);
  }
  Tcl_SetObjResult(interp, list);
  return TCL_OK;
}

int CmdLocation(ClientData, Tcl_Interp* interp, int objc,
                Tcl_Obj* const objv[]) {
  if (objc != 2) {
    Tcl_WrongNumArgs(interp, 1, objv, "offeringId");
    return TCL_ERROR;
  }
  long long id = 0;
  if (Tcl_GetWideIntFromObj(interp, objv[1], &id) != TCL_OK) {
    return TCL_ERROR;
  }
  auto loc = g_catalog->location_for_offering(id);
  if (!loc) {
    Tcl_SetObjResult(interp, Tcl_NewStringObj(loc.error().message.c_str(), -1));
    return TCL_ERROR;
  }
  Tcl_Obj* dict = Tcl_NewDictObj();
  auto put_s = [&](const char* k, const std::string& v) {
    Tcl_DictObjPut(interp, dict, Tcl_NewStringObj(k, -1),
                   Tcl_NewStringObj(v.c_str(), -1));
  };
  put_s("name", loc->name);
  put_s("line1", loc->line1);
  put_s("line2", loc->line2);
  put_s("city", loc->city);
  put_s("postal", loc->postal);
  Tcl_SetObjResult(interp, dict);
  return TCL_OK;
}

int CmdInstructors(ClientData, Tcl_Interp* interp, int objc,
                   Tcl_Obj* const objv[]) {
  if (objc != 2) {
    Tcl_WrongNumArgs(interp, 1, objv, "offeringId");
    return TCL_ERROR;
  }
  long long id = 0;
  if (Tcl_GetWideIntFromObj(interp, objv[1], &id) != TCL_OK) {
    return TCL_ERROR;
  }
  auto instructors = g_catalog->instructors_for_offering(id);
  if (!instructors) {
    Tcl_SetObjResult(
        interp, Tcl_NewStringObj(instructors.error().message.c_str(), -1));
    return TCL_ERROR;
  }
  Tcl_Obj* list = Tcl_NewListObj(0, nullptr);
  for (const auto& i : *instructors) {
    Tcl_Obj* row = Tcl_NewDictObj();
    Tcl_DictObjPut(interp, row, Tcl_NewStringObj("name", -1),
                   Tcl_NewStringObj(i.name.c_str(), -1));
    Tcl_DictObjPut(interp, row, Tcl_NewStringObj("title", -1),
                   Tcl_NewStringObj(i.title.c_str(), -1));
    Tcl_DictObjPut(interp, row, Tcl_NewStringObj("credentials", -1),
                   Tcl_NewStringObj(i.credentials.c_str(), -1));
    Tcl_DictObjPut(interp, row, Tcl_NewStringObj("bio", -1),
                   Tcl_NewStringObj(i.bio.c_str(), -1));
    Tcl_DictObjPut(interp, row, Tcl_NewStringObj("specialties", -1),
                   Tcl_NewStringObj(i.specialties.c_str(), -1));
    Tcl_ListObjAppendElement(interp, list, row);
  }
  Tcl_SetObjResult(interp, list);
  return TCL_OK;
}

}  // namespace

int RegisterCatalogCommands(Tcl_Interp* interp, ports::ICatalogService* catalog) {
  g_catalog = catalog;
  Tcl_CreateObjCommand(interp, "::train::inventory", CmdInventory, nullptr,
                       nullptr);
  Tcl_CreateObjCommand(interp, "::train::courses", CmdCourses, nullptr,
                       nullptr);
  Tcl_CreateObjCommand(interp, "::train::course_detail", CmdCourseDetail,
                       nullptr, nullptr);
  Tcl_CreateObjCommand(interp, "::train::modules", CmdModules, nullptr,
                       nullptr);
  Tcl_CreateObjCommand(interp, "::train::offerings", CmdOfferings, nullptr,
                       nullptr);
  Tcl_CreateObjCommand(interp, "::train::location", CmdLocation, nullptr,
                       nullptr);
  Tcl_CreateObjCommand(interp, "::train::instructors", CmdInstructors, nullptr,
                       nullptr);
  return TCL_OK;
}

}  // namespace train::presentation

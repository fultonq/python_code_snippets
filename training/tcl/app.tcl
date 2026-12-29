# Professional training & certification desktop UI (Tcl/Tk).
# Presentation-only: all data comes from ::train::* C++ commands (DIP).

package require Tk

wm title . "Professional Training & Certification"
wm geometry . 1100x720

ttk::style theme use clam

set ::selectedCourse ""
set ::selectedOffering ""

# --- Toolbar -----------------------------------------------------------------
ttk::frame .toolbar
pack .toolbar -side top -fill x -padx 6 -pady 4

ttk::button .toolbar.enroll -text "Make Booking" -command {
  tk_messageBox -type ok -icon info -title "Booking" \
    -message "Select a course offering with an open enrollment window, then confirm booking in a follow-up build."
}
ttk::button .toolbar.bookings -text "Show Bookings" -command {
  set inv [::train::inventory]
  tk_messageBox -type ok -icon info -title "Inventory" \
    -message "Primary records: [dict get $inv primary_total]\nActive students: [dict get $inv students_active]\nFormer students: [dict get $inv students_former]"
}
ttk::button .toolbar.exit -text "Exit" -command { destroy . }
pack .toolbar.enroll .toolbar.bookings -side left -padx 4
pack .toolbar.exit -side right -padx 4

# --- Main grid ---------------------------------------------------------------
ttk::panedwindow .main -orient vertical
pack .main -fill both -expand 1 -padx 6 -pady 4

ttk::panedwindow .top -orient horizontal
ttk::panedwindow .bottom -orient horizontal
.main add .top -weight 1
.main add .bottom -weight 1

# Courses
ttk::labelframe .top.courses -text "Courses"
.top add .top.courses -weight 1
ttk::treeview .top.courses.tree -columns {code title duration price} -show headings \
  -selectmode browse
foreach {col w} {code 70 title 280 duration 80 price 100} {
  .top.courses.tree heading $col -text [string totitle $col]
  .top.courses.tree column $col -width $w -anchor w
}
ttk::scrollbar .top.courses.sy -orient vertical -command {.top.courses.tree yview}
.top.courses.tree configure -yscrollcommand {.top.courses.sy set}
pack .top.courses.sy -side right -fill y
pack .top.courses.tree -fill both -expand 1

# Offerings
ttk::labelframe .top.offerings -text "Schedule / Enrollment"
.top add .top.offerings -weight 1
ttk::treeview .top.offerings.tree -columns {id start end enroll seats} -show headings \
  -selectmode browse
foreach {col label w} {
  id Id 50
  start Start 100
  end End 100
  enroll Enrollment 170
  seats Seats 60
} {
  .top.offerings.tree heading $col -text $label
  .top.offerings.tree column $col -width $w -anchor w
}
ttk::scrollbar .top.offerings.sy -orient vertical -command {.top.offerings.tree yview}
.top.offerings.tree configure -yscrollcommand {.top.offerings.sy set}
pack .top.offerings.sy -side right -fill y
pack .top.offerings.tree -fill both -expand 1

# Course detail
ttk::labelframe .bottom.detail -text "Course Details"
.bottom add .bottom.detail -weight 1
text .bottom.detail.text -wrap word -height 16 -state disabled
ttk::scrollbar .bottom.detail.sy -orient vertical -command {.bottom.detail.text yview}
.bottom.detail.text configure -yscrollcommand {.bottom.detail.sy set}
pack .bottom.detail.sy -side right -fill y
pack .bottom.detail.text -fill both -expand 1

# Location + instructors
ttk::notebook .bottom.side
.bottom add .bottom.side -weight 1
ttk::frame .bottom.side.loc
ttk::frame .bottom.side.inst
.bottom.side add .bottom.side.loc -text "Location"
.bottom.side add .bottom.side.inst -text "Instructor(s)"

text .bottom.side.loc.text -wrap word -height 16 -state disabled
pack .bottom.side.loc.text -fill both -expand 1

text .bottom.side.inst.text -wrap word -height 16 -state disabled
pack .bottom.side.inst.text -fill both -expand 1

# Status
ttk::label .status -anchor w -text "Ready"
pack .status -side bottom -fill x -padx 6 -pady 2

proc set_text {widget content} {
  $widget configure -state normal
  $widget delete 1.0 end
  $widget insert end $content
  $widget configure -state disabled
}

proc load_courses {} {
  .top.courses.tree delete [.top.courses.tree children {}]
  foreach row [::train::courses] {
    .top.courses.tree insert {} end -iid [dict get $row code] -values [list \
      [dict get $row code] \
      [dict get $row title] \
      "[dict get $row duration_hours]h" \
      [dict get $row price]]
  }
  set first [lindex [.top.courses.tree children {}] 0]
  if {$first ne ""} {
    .top.courses.tree selection set $first
    .top.courses.tree focus $first
    on_course_select
  }
}

proc on_course_select {} {
  set sel [.top.courses.tree selection]
  if {$sel eq ""} { return }
  set ::selectedCourse $sel
  set detail [::train::course_detail $sel]
  set modules [::train::modules $sel]

  set body ""
  append body "[dict get $detail title]\n\n"
  append body "Course Code: [dict get $detail code]\n"
  append body "Format: [dict get $detail format]\n"
  append body "Duration: [dict get $detail duration_hours] hours\n"
  append body "Price: [dict get $detail price]\n"
  append body "Students: [dict get $detail max_students] (maximum)\n\n"
  append body "Description:\n[dict get $detail description]\n\n"
  append body "Prerequisites:\n[dict get $detail prerequisites]\n\n"
  append body "Objectives:\n[dict get $detail objectives]\n\n"
  append body "Modules Covered:\n"
  foreach m $modules {
    append body "  [dict get $m sequence]. [dict get $m code] — [dict get $m title] ([dict get $m hours]h)\n"
    append body "     [dict get $m summary]\n"
  }
  set_text .bottom.detail.text $body

  .top.offerings.tree delete [.top.offerings.tree children {}]
  foreach o [::train::offerings $sel] {
    set enroll "[dict get $o enroll_open] → [dict get $o enroll_close]"
    .top.offerings.tree insert {} end -iid [dict get $o id] -values [list \
      [dict get $o id] \
      [dict get $o start] \
      [dict get $o end] \
      $enroll \
      [dict get $o seats_remaining]]
  }
  set first [lindex [.top.offerings.tree children {}] 0]
  if {$first ne ""} {
    .top.offerings.tree selection set $first
    .top.offerings.tree focus $first
    on_offering_select
  } else {
    set_text .bottom.side.loc.text ""
    set_text .bottom.side.inst.text ""
  }
}

proc offering_price {offeringId courseCode} {
  foreach o [::train::offerings $courseCode] {
    if {[dict get $o id] == $offeringId} {
      if {[dict exists $o price_override]} {
        return "[dict get $o price_override] (offering override)"
      }
      break
    }
  }
  set detail [::train::course_detail $courseCode]
  return "[dict get $detail price] (catalog)"
}

proc on_offering_select {} {
  set sel [.top.offerings.tree selection]
  if {$sel eq ""} { return }
  set ::selectedOffering $sel

  set loc [::train::location $sel]
  set locBody "[dict get $loc name]\n\n"
  append locBody "[dict get $loc line1]\n"
  if {[dict get $loc line2] ne ""} {
    append locBody "[dict get $loc line2]\n"
  }
  append locBody "[dict get $loc city]\n[dict get $loc postal]\n"
  append locBody "\nPrice: [offering_price $sel $::selectedCourse]\n"
  set_text .bottom.side.loc.text $locBody

  set instBody ""
  foreach i [::train::instructors $sel] {
    append instBody "[dict get $i name]\n"
    append instBody "[dict get $i title]  ·  [dict get $i credentials]\n"
    append instBody "Specialties: [dict get $i specialties]\n"
    append instBody "[dict get $i bio]\n\n"
  }
  if {$instBody eq ""} {
    set instBody "No instructors linked to this offering."
  }
  set_text .bottom.side.inst.text $instBody
  .status configure -text "Course $::selectedCourse · Offering $sel · [offering_price $sel $::selectedCourse]"
}

bind .top.courses.tree <<TreeviewSelect>> on_course_select
bind .top.offerings.tree <<TreeviewSelect>> on_offering_select

set inv [::train::inventory]
.status configure -text "Loaded [dict get $inv primary_total] primary records (3-year catalog)"
load_courses

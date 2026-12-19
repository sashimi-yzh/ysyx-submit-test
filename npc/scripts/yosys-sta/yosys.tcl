# NPC-local wrapper around the upstream yosys-sta synthesis script.
# The upstream script does not forward include paths or Verilog defines.

set upstream_dir $::env(YSYX_YOSYS_SCRIPT_DIR)
set upstream_file [file join $upstream_dir yosys.tcl]

set fp [open $upstream_file r]
set script [read $fp]
close $fp

set common_source {source "[file dirname [info script]]/common.tcl"}
if {[string first $common_source $script] < 0} {
  error "cannot find common.tcl source line in $upstream_file"
}
set script [string map [list $common_source "source {$upstream_dir/common.tcl}"] $script]

set include_setup {set VERILOG_INCLUDE_DIRS    ""}
set include_replacement {
set VERILOG_INCLUDE_DIRS [split $::env(VERILOG_INCLUDE_DIRS)]
set VERILOG_DEFINES [split $::env(VERILOG_DEFINES)]
}
if {[string first $include_setup $script] < 0} {
  error "cannot find VERILOG_INCLUDE_DIRS declaration in $upstream_file"
}
set script [string map [list $include_setup $include_replacement] $script]

set read_setup {  read_verilog -sv $file}
set read_replacement {
  set read_args [list]
  foreach dir $VERILOG_INCLUDE_DIRS {
    lappend read_args -I $dir
  }
  foreach define $VERILOG_DEFINES {
    lappend read_args -D $define
  }
  read_verilog -sv {*}$read_args $file
}
if {[string first $read_setup $script] < 0} {
  error "cannot find read_verilog command in $upstream_file"
}
set script [string map [list $read_setup $read_replacement] $script]

eval $script

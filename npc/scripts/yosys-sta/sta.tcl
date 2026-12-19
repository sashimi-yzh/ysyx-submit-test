# NPC-local wrapper around the upstream yosys-sta STA script.
# It keeps common.tcl resolving from the upstream yosys-sta directory.

set upstream_dir $::env(YSYX_YOSYS_SCRIPT_DIR)
set upstream_file [file join $upstream_dir sta.tcl]

set fp [open $upstream_file r]
set script [read $fp]
close $fp

set common_source {source "[file dirname [info script]]/common.tcl"}
if {[string first $common_source $script] < 0} {
  error "cannot find common.tcl source line in $upstream_file"
}
set script [string map [list $common_source "source {$upstream_dir/common.tcl}"] $script]

eval $script

#*****************************************************************************************
# clean_vitis.tcl
#
# Removes all Vitis-generated artifacts from vitis/workspace/, preserving tracked
# source files (src/ directories inside each app project).
#
# Removed:
#   workspace/.metadata/              (Eclipse workspace metadata)
#   workspace/.analytics              (Vitis analytics file)
#   workspace/motor_platform/         (generated BSP/platform)
#   workspace/motor_model_app_system/ (generated system project)
#   workspace/RemoteSystemsTempFiles/
#   workspace/IDE.log
#   workspace/motor_model_app/  - everything EXCEPT src/
#   vitis/.xil/                       (Xilinx temp files)
#   vitis/Packages/                   (Vitis package cache)
#
# Usage (from XSCT console or plain tclsh):
#   tclsh /path/to/Zedboard_motor_model/vitis/clean_vitis.tcl
#*****************************************************************************************

set script_dir [file dirname [info script]]
set workspace  [file normalize "$script_dir/workspace"]

proc remove_path {p} {
    if {[file exists $p]} {
        file delete -force $p
        puts "INFO: Removed $p"
    }
}

# Remove workspace-level generated artifacts
foreach entry {
    .metadata
    .analytics
    motor_platform
    motor_model_app_system
    RemoteSystemsTempFiles
    IDE.log
} {
    remove_path [file join $workspace $entry]
}

# Remove vitis/-level generated artifacts
foreach entry {
    .xil
    Packages
} {
    remove_path [file join $script_dir $entry]
}

# For app project: remove everything except src/
set app_dir [file join $workspace "motor_model_app"]
if {[file isdirectory $app_dir]} {
    foreach entry [glob -nocomplain -directory $app_dir *] {
        if {[file tail $entry] eq "src"} continue
        file delete -force $entry
        puts "INFO: Removed $entry"
    }
}

puts "INFO: Vitis clean complete."

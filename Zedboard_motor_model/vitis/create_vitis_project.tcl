#*****************************************************************************************
# create_vitis_project.tcl
#
# Creates a Vitis workspace with:
#   1. A platform project from the exported XSA (motor.xsa)
#   2. motor_model_app - bare-metal C application (DC motor plant model)
#
# Usage (from XSCT console or batch mode):
#   xsct /path/to/Zedboard_motor_model/vitis/create_vitis_project.tcl
#   xsct /path/to/Zedboard_motor_model/vitis/create_vitis_project.tcl --skip-platform
#
# Arguments:
#   --skip-platform   Skip platform creation (use if platform already exists in workspace)
#
# Requires: Zedboard_motor_model/motor.xsa
#*****************************************************************************************

set script_dir [file dirname [info script]]
set origin_dir [file normalize "$script_dir/.."]

set xsa_file  [file normalize "$origin_dir/motor.xsa"]
set workspace [file normalize "$script_dir/workspace"]

# Parse arguments
set skip_platform 0
if { [lsearch $argv "--skip-platform"] >= 0 } {
    set skip_platform 1
}

# Set workspace
setws $workspace

# Step 1: Create platform project from XSA
if { $skip_platform } {
    puts "INFO: Skipping platform creation (--skip-platform specified)"
    platform active motor_platform
} else {
    if { ![file isfile $xsa_file] } {
        error "ERROR: XSA file not found at $xsa_file"
    }
    puts "INFO: Creating platform project..."
    platform create -name motor_platform \
        -hw $xsa_file \
        -os standalone \
        -proc ps7_cortexa9_0

    platform write
    platform active motor_platform

    # Set UART1 (MIO48/49, USB-UART bridge) as stdin/stdout for xil_printf
    # Default is UART0 (MIO14/15) which is used for the STM32 link
    bsp setosversion standalone
    bsp config stdin  ps7_uart_1
    bsp config stdout ps7_uart_1
    bsp regenerate

    platform generate
}

# Step 2: Create motor_model_app - bare-metal C application
puts "INFO: Creating motor_model_app application project..."
if { [catch {app list} app_list] == 0 && [lsearch $app_list "motor_model_app"] >= 0 } {
    puts "INFO: Removing existing motor_model_app project..."
    app remove motor_model_app
}
app create -name motor_model_app \
    -platform motor_platform \
    -domain standalone_domain \
    -template {Empty Application(C)}

# Set include paths
app config -name motor_model_app include-path {${workspace_loc:/${ProjName}/src/drv}}
app config -name motor_model_app include-path {${workspace_loc:/${ProjName}/src/include}}
app config -name motor_model_app include-path {${workspace_loc:/${ProjName}/src/app}}

# Link math library for fmodf
app config -name motor_model_app libraries m

puts "INFO: motor_model_app sources are in $workspace/motor_model_app/src/ (tracked in git)"

# Step 3: Build
puts "INFO: Building..."
sysproj build -all

puts "INFO: Vitis workspace created at $workspace"
puts "INFO: Open Vitis and set workspace to $workspace to view the project."

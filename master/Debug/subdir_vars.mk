################################################################################
# Automatically-generated file. Do not edit!
################################################################################

SHELL = cmd.exe

# Add inputs and outputs from these tool invocations to the build variables 
SYSCFG_SRCS += \
../master.syscfg 

C_SRCS += \
../gps_parse.c \
../gps_uart.c \
../main.c \
./ti_msp_dl_config.c \
./boot_config.c \
C:/ti/mspm0_sdk_2_09_00_01/source/ti/devices/msp/m0p/startup_system_files/ticlang/startup_mspm0g350x_ticlang.c \
../minmea.c \
../minmea_shim.c \
../si5351lib.c 

GEN_CMDS += \
./device_linker.cmd 

GEN_FILES += \
./device_linker.cmd \
./device.opt \
./ti_msp_dl_config.c \
./boot_config.c 

C_DEPS += \
./gps_parse.d \
./gps_uart.d \
./main.d \
./ti_msp_dl_config.d \
./boot_config.d \
./startup_mspm0g350x_ticlang.d \
./minmea.d \
./minmea_shim.d \
./si5351lib.d 

GEN_OPTS += \
./device.opt 

OBJS += \
./gps_parse.o \
./gps_uart.o \
./main.o \
./ti_msp_dl_config.o \
./boot_config.o \
./startup_mspm0g350x_ticlang.o \
./minmea.o \
./minmea_shim.o \
./si5351lib.o 

GEN_MISC_FILES += \
./device.cmd.genlibs \
./ti_msp_dl_config.h \
./Event.dot \
./boot_config.h 

OBJS__QUOTED += \
"gps_parse.o" \
"gps_uart.o" \
"main.o" \
"ti_msp_dl_config.o" \
"boot_config.o" \
"startup_mspm0g350x_ticlang.o" \
"minmea.o" \
"minmea_shim.o" \
"si5351lib.o" 

GEN_MISC_FILES__QUOTED += \
"device.cmd.genlibs" \
"ti_msp_dl_config.h" \
"Event.dot" \
"boot_config.h" 

C_DEPS__QUOTED += \
"gps_parse.d" \
"gps_uart.d" \
"main.d" \
"ti_msp_dl_config.d" \
"boot_config.d" \
"startup_mspm0g350x_ticlang.d" \
"minmea.d" \
"minmea_shim.d" \
"si5351lib.d" 

GEN_FILES__QUOTED += \
"device_linker.cmd" \
"device.opt" \
"ti_msp_dl_config.c" \
"boot_config.c" 

C_SRCS__QUOTED += \
"../gps_parse.c" \
"../gps_uart.c" \
"../main.c" \
"./ti_msp_dl_config.c" \
"./boot_config.c" \
"C:/ti/mspm0_sdk_2_09_00_01/source/ti/devices/msp/m0p/startup_system_files/ticlang/startup_mspm0g350x_ticlang.c" \
"../minmea.c" \
"../minmea_shim.c" \
"../si5351lib.c" 

SYSCFG_SRCS__QUOTED += \
"../master.syscfg" 



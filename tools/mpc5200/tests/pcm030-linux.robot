*** Comments ***
U-Boot 2017.05 (pcm030_defconfig) and Linux 6.6 (mpc5200_defconfig, pcm030.dtb, built-in
initramfs) on the phyCORE-MPC5200B-tiny model. Pass the images as variables:
renode-test tools/mpc5200/tests/pcm030-linux.robot --variable UBOOT:<u-boot.bin>
--variable UIMAGE:<uImage> --variable DTB:<pcm030.dtb>

*** Variables ***
${UBOOT}            /dev/shm/mpc5200/ub-pcm030/u-boot.bin
${UIMAGE}           /dev/shm/mpc5200/run/uImage
${DTB}              /dev/shm/mpc5200/run/pcm030.dtb

*** Keywords ***
Create Machine
    Execute Command             mach create "pcm030"
    Execute Command             machine LoadPlatformDescription @platforms/boards/phycore-mpc5200b-tiny.repl
    Execute Command             sysbus LoadBinary @${UBOOT} 0xFFF00000
    Execute Command             sysbus LoadBinary @${UIMAGE} 0x01000000
    Execute Command             sysbus LoadBinary @${DTB} 0x00F00000
    Create Terminal Tester      sysbus.psc3    defaultPauseEmulation=true

*** Test Cases ***
Should Boot U-Boot
    Create Machine
    Wait For Line On Uart       CPU:   MPC5200 v2.1, Core v1.1 at 400 MHz    timeout=20
    Wait For Line On Uart       DRAM:  64 MiB
    Wait For Line On Uart       Hit any key to stop autoboot    treatAsRegex=false    timeout=20
    Write Line To Uart          ${EMPTY}
    Wait For Prompt On Uart     uboot>
    Write Line To Uart          date
    Wait For Line On Uart       Date:
    Provides                    uboot-prompt

Should Boot Linux To Init
    Requires                    uboot-prompt
    Write Line To Uart          setenv bootm_mapsize 0x2000000; setenv bootm_size 0x2000000
    Wait For Prompt On Uart     uboot>
    Write Line To Uart          setenv bootargs console=ttyPSC0,115200
    Wait For Prompt On Uart     uboot>
    Write Line To Uart          bootm 0x01000000 - 0x00F00000
    Wait For Line On Uart       Starting kernel    timeout=60
    Wait For Line On Uart       Linux version 6.6.66    timeout=120
    Wait For Line On Uart       mpc5200 init: Linux 6.6.66 ppc    timeout=300
    Wait For Prompt On Uart     mpc5200#    timeout=60
    Provides                    linux-shell

Should Run Commands And Keep Time
    Requires                    linux-shell
    Write Line To Uart          echo hello-mpc5200
    Wait For Line On Uart       hello-mpc5200
    Write Line To Uart          sleep 2
    Wait For Line On Uart       slept (19[5-9][0-9]|20[0-4][0-9]) ms    treatAsRegex=true    timeout=60
    Write Line To Uart          interrupts
    Wait For Line On Uart       MPC52xx

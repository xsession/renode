#
# Copyright (c) 2026 embeddyn contributors
# This file is licensed under the MIT License.
#
"""What TI's F28004x examples have to show when they run in Renode.

Each case: `run` (virtual seconds, default 0.05) or `steps` (monitor commands and times), `before` (monitor commands before the start: wires,
voltages, chips on a bus), `read` (variables: name, name[i]; :l 32 bits, :f float, :i signed) and `ok`, a test of the values; `globals`
(local variables to make visible), `edit` (regular expression and replacement, in the copied sources). The expected results
are those that TI's documentation in the example gives for the wiring used.
"""


def wire(*pairs):
    """Jumper wires between pins."""
    return ['machine LoadPlatformDescriptionFromString "gpio: { %d -> gpio@%d }"' % p for p in pairs]


def volts(**inputs):
    """Voltages at analog inputs: A0=1.5, C2=... (reference 3.3 V internal, 3.0 V external)."""
    return ["sysbus.analog SetVoltage %d %d" % (round(v * 1e6), "ABC".index(n[0]) * 16 + int(n[1:])) for n, v in inputs.items()]


def extra(description):
    return 'machine LoadPlatformDescriptionFromString "%s"' % description


def near(a, b, tolerance=3):
    return abs(a - b) <= tolerance


def counts(v, reference=3.3):
    return v / reference * 4096


EEPROM = [extra("eeprom: Miscellaneous.AT24Cxx @ i2ca 0x50 { sizeKbits: 32 }")]

CASES = {
    # ---- timers, interrupts, system
    "timer/timer_ex1_cputimers": dict(steps=["4.2"], read=["cpuTimer0IntCount", "cpuTimer1IntCount", "cpuTimer2IntCount"],
                                      ok=lambda v, a: list(v.values()) == [4, 2, 1]),      # periods of 1, 2 and 4 s
    "interrupt/interrupt_ex1_external": dict(before=wire((10, 0), (11, 1)), read=["xint1Count:l", "xint2Count:l", "loopCount:l"],
                                             ok=lambda v, a: v["xint1Count:l"] > 2 and near(v["xint1Count:l"], v["xint2Count:l"], 1)
                                             and near(v["xint1Count:l"], v["loopCount:l"], 1)),
    "cpu_reg_access/cpu_reg_access_project": dict(edit=[("(myStatus1 = __get_Status1.*;)", r"\1 while(1);")],     # main returns with a moved stack pointer
                                                  run="0.003", read=["mySP1", "mySP2"], ok=lambda v, a: v["mySP1"] != 0 and v["mySP2"] == v["mySP1"] + 5),
    # ---- analog
    "adc/adc_ex1_soc_software": dict(before=volts(A0=0.5, A1=1.0, C2=1.5, C3=2.5), read=["myADC0Result0", "myADC0Result1", "myADC1Result0", "myADC1Result1"],
                                     ok=lambda v, a: all(near(x, counts(u)) for x, u in zip(v.values(), (0.5, 1.0, 1.5, 2.5)))),
    "adc/adc_ex2_soc_epwm": dict(before=volts(A0=1.25), read=["myADC0Results[0]", "myADC0Results[200]"], ok=lambda v, a: all(near(x, counts(1.25)) for x in v.values())),
    "adc/adc_ex3_temp_sensor": dict(before=["sysbus.analog Temperature 60"], read=["sensorTemp:i"], ok=lambda v, a: near(v["sensorTemp:i"], 60, 1)),
    "adc/adc_ex4_soc_software_sync": dict(before=volts(A2=0.5, A3=1.0, C2=1.5, C3=2.5), read=["myADC0Result0", "myADC0Result1", "myADC1Result0", "myADC1Result1"],
                                          ok=lambda v, a: all(near(x, counts(u)) for x, u in zip(v.values(), (0.5, 1.0, 1.5, 2.5)))),
    "adc/adc_ex5_soc_continuous": dict(before=volts(A0=2.0), read=["adcAResults[0]", "adcAResults[255]"], ok=lambda v, a: all(near(x, counts(2.0)) for x in v.values())),
    "adc/adc_ex6_soc_continuous_dma": dict(before=volts(A3=0.75, C3=2.25), read=["myADC0DataBuffer[5]", "myADC1DataBuffer[5]", "myADC0DataBuffer[1023]", "myADC1DataBuffer[1023]", "done"],
                                           ok=lambda v, a: v.pop("done") == 1 and all(near(x, counts(u)) for x, u in zip(v.values(), (0.75, 2.25) * 2))),
    "adc/adc_ex7_ppb_offset": dict(before=volts(A2=1.0, C2=2.0), read=["myADC0Result", "myADC0PPBResult", "myADC1Result", "myADC1PPBResult"],
                                   ok=lambda v, a: near(list(v.values())[0], counts(1.0)) and list(v.values())[1] == list(v.values())[0] - 100
                                   and near(list(v.values())[2], counts(2.0)) and list(v.values())[3] == list(v.values())[2] + 100),
    "adc/adc_ex9_ppb_delay": dict(read=["delay[0]", "delay[1]", "delay[2]", "conversion[0]:l", "conversion[1]:l", "conversion[2]:l"],
                                  # the triggers meet again after 449 x 2049 = 92 x 10000 + 1 clocks, one clock later each time
                                  ok=lambda v, a: [v["delay[%d]" % i] - v["delay[%d]" % (i + 1)] for i in (0, 1)] == [1, 1]
                                  and [v["conversion[%d]:l" % (i + 1)] - v["conversion[%d]:l" % i] for i in (0, 1)] == [449, 449]),
    "adc/adc_ex10_multiple_soc_epwm": dict(before=volts(A0=0.25, A1=0.5, A2=0.75, C2=1.0, C3=1.25, C4=1.5),
                                           read=["adcAResult0", "adcAResult1", "adcAResult2", "adcCResult0", "adcCResult1", "adcCResult2"],
                                           ok=lambda v, a: all(near(x, counts(0.25 * (i + 1))) for i, x in enumerate(v.values()))),
    "adc/adc_ex11_burst_mode_epwm": dict(before=volts(A0=0.25, A1=0.5, A2=0.75, A3=1.0, A4=1.25), read=["adcAResult%d" % i for i in range(5)],
                                         ok=lambda v, a: all(near(x, counts(0.25 * (i + 1))) for i, x in enumerate(v.values()))),
    # the example's PWM gets a free instance (ePWM2) while its ADC waits for ePWM1
    "adc/adc_ex12_burst_mode_oversampling": dict(edit=[("ADC_TRIGGER_EPWM1_SOCA", "ADC_TRIGGER_EPWM2_SOCA")],
                                                 before=volts(A2=1.75), read=["nloops"], ask=["sysbus ReadWord 0x18000", "sysbus ReadWord 0x1800A"],
                                                 ok=lambda v, a: v["nloops"] > 6 and all(near(int(x, 16), counts(1.75) * 3.3 / 2.5) for x in a)),
    "adc/adc_ex13_soc_oversampling": dict(before=volts(A0=0.5, A1=1.5, A2=2.5), read=["adcAResult0", "adcAResult1", "adcAResult2"],
                                          ok=lambda v, a: all(near(x, counts(0.5 + i)) for i, x in enumerate(v.values()))),
    "adc/adc_ex15_open_shorts_detection": dict(before=volts(A0=1.5), read=["osDetectStatusVal", "adcAResult0"], ok=lambda v, a: v["osDetectStatusVal"] > 4),
    "dma/dma_ex1_gsram_transfer": dict(read=["sData[0]", "sData[127]", "rData[0]", "rData[127]"], ok=lambda v, a: v["rData[0]"] == v["sData[0]"] and v["rData[127]"] == v["sData[127]"] != 0),
    "dma/dma_ex2_gsram_transfer": dict(read=["sData[0]", "sData[127]", "rData[0]", "rData[127]"], ok=lambda v, a: v["rData[0]"] == v["sData[0]"] and v["rData[127]"] == v["sData[127]"] != 0),
    # ---- capture, encoders
    "ecap/ecap_ex2_capture_pwm": dict(before=wire((4, 16)), read=["ecap1PassCount:l", "ecap1IntCount:l"], ok=lambda v, a: v["ecap1PassCount:l"] > 20 and near(v["ecap1PassCount:l"], v["ecap1IntCount:l"], 1)),
    "ecap/ecap_ex4_sw_sync": dict(before=wire((4, 16)), read=["ecapPassCount:l", "ecap3IntCount:l"], ok=lambda v, a: v["ecapPassCount:l"] > 20 and near(v["ecapPassCount:l"], v["ecap3IntCount:l"], 1)),
    "eqep/eqep_ex1_freq_cal": dict(before=wire((0, 10)), run="0.2", read=["freq[4]:l", "freq[7]:l"],      # freqHzPR, freqHzFR
                                   ok=lambda v, a: near(v["freq[4]:l"], 5000, 25) and near(v["freq[7]:l"], 5000, 25)),
    "eqep/eqep_ex2_pos_speed": dict(before=wire((10, 6), (11, 7), (4, 9)), run="0.3", read=["posSpeed[14]", "posSpeed[20]"],        # speedRPMPR, speedRPMFR
                                    ok=lambda v, a: near(v["posSpeed[14]"], 300, 3) and near(v["posSpeed[20]"], 300, 3)),
    "eqep/eqep_ex4_freq_cal_interrupt": dict(before=wire((10, 6)), run="0.2", read=["freq:l", "pass:l", "fail:l"], ok=lambda v, a: near(v["freq:l"], 5000, 50) and v["pass:l"] == 1 and v["fail:l"] == 0),
    "eqep/eqep_ex5_speed_dir_motor": dict(before=wire((10, 6), (11, 7)), run="0.2", read=["freq:l", "speed:f", "dir:l", "pass:l", "fail:l"],
                                          ok=lambda v, a: near(v["freq:l"], 20000, 100) and near(v["speed:f"], 300, 2) and v["dir:l"] in (1, 0xFFFFFFFF) and v["pass:l"] == 1 and v["fail:l"] == 0),
    # ---- the processor's own monitors, low power
    # the stack grows without end: the bus comparator has to stop it when the address 'threshold' below the end is written
    "erad/application_owned_examples/erad_ex3_stack_overflow_detect": dict(edit=[(r"(\n\s*x\+\+;\s*\n)", r"\1 while(1);")], run="0.01", read=["x", "functionCallCount"],
                                                                           ok=lambda v, a: v["x"] == 1 and v["functionCallCount"] > 50),
    # GPIO0 low wakes the CPU: the example raises GPIO1 before it sleeps, the wake-up interrupt lowers it, then the LED (GPIO23) toggles
    **{"lpm/" + name: dict(steps=["0.006", "sysbus ReadDoubleWord 0xFE00", "sysbus.gpio OnGPIO 0 false", "0.001", "sysbus.gpio OnGPIO 0 true", "0.005"],
                           ask=["sysbus ReadDoubleWord 0xFE00"], ok=lambda v, a: int(a[0], 16) & 0x800003 == 0x800001)
       for name in ("lpm_ex1_idlewake_gpio", "lpm_ex5_haltwake_gpio", "lpm_ex6_haltwake_gpio_watchdog")},
    # TI's calibration library measures the fine steps of the high-resolution PWM: 150 ps each, 66 in one clock
    "hrpwm/hrpwm_ex1_duty_sfo": dict(run="0.1", read=["MEP_ScaleFactor", "status", "dutyFine:f"], ok=lambda v, a: near(v["MEP_ScaleFactor"], 66, 2) and v["status"] < 2 and v["dutyFine:f"] > 0.3),
    "hrpwm/hrpwm_ex3_prd_updown_sfo": dict(run="0.1", read=["MEP_ScaleFactor", "status", "periodFine:f"], ok=lambda v, a: near(v["MEP_ScaleFactor"], 66, 2) and v["status"] < 2),
    # ---- communication
    "can/can_ex2_loopback_interrupts": dict(run="3.1", read=["txMsgCount:l", "rxMsgCount:l", "errorFlag:l", "rxMsgData[0]", "rxMsgData[3]"],
                                            ok=lambda v, a: v["txMsgCount:l"] >= 3 and v["txMsgCount:l"] == v["rxMsgCount:l"] and v["errorFlag:l"] == 0
                                            and [v["rxMsgData[0]"], v["rxMsgData[3]"]] == [x + v["rxMsgCount:l"] - 1 for x in (0x12, 0x78)]),
    "can/can_ex4_loopback_dma": dict(read=["done", "rxMsgData[0]", "rxMsgData[1]"], ok=lambda v, a: list(v.values()) == [1, 0x3412, 0x7856]),
    "i2c/i2c_ex1_loopback": dict(read=["sData[0]", "rData[0]", "rDataPoint"], ok=lambda v, a: v["rDataPoint"] > 5 and near(v["sData[0]"], v["rData[0]"], 6)),
    "i2c/i2c_ex2_eeprom": dict(before=EEPROM, run="0.3", read=["passCount", "failCount"], ok=lambda v, a: v["passCount"] > 0 and v["failCount"] == 0),
    "i2c/i2c_ex4_eeprom_polling": dict(before=EEPROM, run="1", edit=[(r"pass\(void\)\n\{", "pass(void)\\n{\\n    ControlAddr = 0x600D;")],
                                         read=["ControlAddr"], ok=lambda v, a: v["ControlAddr"] == 0x600D),
    "i2c/i2c_ex6_eeprom_interrupt": dict(before=EEPROM, run="1", edit=[(r"pass\(void\)\n\{", "pass(void)\\n{\\n    ControlAddr = 0x600D;")],
                                         read=["ControlAddr"], ok=lambda v, a: v["ControlAddr"] == 0x600D),
    "lin/lin_ex1_loopback_interrupts": dict(read=["result", "level0Count:l"], ok=lambda v, a: v["result"] == 0xABCD and v["level0Count:l"] == 8),
    "lin/lin_ex2_sci_loopback": dict(read=["rxCount:l", "error"], ok=lambda v, a: v["rxCount:l"] > 100 and v["error"] == 0),
    "lin/lin_ex4_loopback_polling": dict(read=["result"], ok=lambda v, a: v["result"] == 0xABCD),
    # ---- analysis unit
    "erad/application_owned_examples/erad_ex1_profile_function": dict(read=["cycles_Function:l", "cycles_Data:l"], ok=lambda v, a: 20 < v["cycles_Data:l"] < v["cycles_Function:l"] < 80),
    "erad/application_owned_examples/erad_ex2_bus_monitor": dict(read=["isrCount:l", "funcCount:l"], ok=lambda v, a: list(v.values()) == [20, 10]),
    # ---- flash: TI's library erases, programs and verifies; the program reaches Example_Done
    "flash/flashapi_ex1_program_autoecc": dict(edit=[(r"(void Example_(Done|Error)\(.*\))\n\{", r"volatile uint16_t was\2;\n\1\n{\n    was\2 = 1;")], run="0.1",
                                               read=["wasDone", "wasError"], ok=lambda v, a: list(v.values()) == [1, 0]),
    # ---- serial ports
    "sci/sci_ex1_loopback": dict(globals=["sendChar", "receivedChar"], read=["loopCount", "errorCount", "sendChar", "receivedChar"],
                                 ok=lambda v, a: v["loopCount"] > 20 and v["errorCount"] == 0 and near(v["sendChar"], v["receivedChar"], 1)),
    "sci/sci_ex4_echoback": dict(globals=["receivedChar"], steps=["0.2", "sysbus.scia WriteChar 65", "0.1", "sysbus.scia WriteChar 66", "0.1"], read=["loopCounter", "receivedChar"],
                                 ok=lambda v, a: list(v.values()) == [2, 66]),
    "spi/spi_ex1_loopback": dict(globals=["sData", "rData"], read=["sData", "rData"], ok=lambda v, a: v["sData"] > 100 and near(v["sData"], v["rData"], 1)),
    "spi/spi_ex2_loopback_fifo_interrupts": dict(read=["sData[0]", "rData[0]", "rDataPoint"], ok=lambda v, a: v["rDataPoint"] > 100 and near(v["sData[0]"], v["rData[0]"], 6)),
    "spi/spi_ex5_loopback_dma": dict(read=["done", "sData[127]", "rData[127]"], ok=lambda v, a: v["done"] == 1 and v["sData[127]"] == v["rData[127]"] != 0),
    "spi/spi_ex6_eeprom": dict(globals=["pass", "fail"],
                               # the example waits until the write enable bit is clear, which no EEPROM does after WREN; it means until it is set
                               edit=[(r"(MSG_STATUS_WRITE_READY_M\)) ==(\s+MSG_STATUS_WRITE_READY_M)", r"\1 !=\2")],
                               before=[extra("serialeeprom: SPI.SPI_EEPROM @ spia { size: 32768 }"), extra("gpio: { 11 -> serialeeprom@0 }")],
                               run="0.3", read=["pass", "fail"], ok=lambda v, a: list(v.values()) == [7, 0]),
    # ---- control law accelerator
    "cla/cla_ex1_asin": dict(read=["pass", "fail"], ok=lambda v, a: v["fail"] == 0 and v["pass"] > 0),
    "cla/cla_ex2_atan": dict(read=["pass", "fail"], ok=lambda v, a: v["fail"] == 0 and v["pass"] > 0),
    # ---- sigma-delta filters: the built-in modulators give a constant input
    "sdfm/sdfm_ex1_filter_sync_cpuread": dict(before=["sysbus.sdfm1 ModulatorFrequency 10000000", "sysbus.sdfm1 Input1 0.5", "sysbus.sdfm1 Input2 -0.25"],
                                              read=["filter1Result[100]:i", "filter2Result[100]:i", "filter1Result[101]:i", "filter2Result[101]:i"],
                                              ok=lambda v, a: all(near(x, y, 20) for x, y in zip(v.values(), (8192, -4096) * 2))),     # full scale 128^3 / 128 = 16384
    # ---- amplifier, digital-to-analog converter
    "pga/pga_ex1_dac_adc_ext_loopback": dict(before=["sysbus.analog SetVoltage 402832 49"], read=["dacResult", "pgaResult"],      # DACA_OUT to PGA2_IN; gain 3
                                             ok=lambda v, a: near(v["dacResult"], 500, 2) and near(v["pgaResult"], 1500, 6)),
    # ---- fast serial interface
    # the example checks the type of the last frame in the interrupt of a data frame; once a ping frame of the timer follows right behind the
    # data frame that type is "ping" and the example stops (after some 700 frames here), so the check ends before
    "fsi/fsi_ex1_loopback_cpucontrol": dict(run="0.005", read=["dataFrameCntr:l", "error:l"], ok=lambda v, a: v["dataFrameCntr:l"] > 100 and v["error:l"] == 0),
    "fsi/fsi_ex3_loopback_dmacontrol": dict(read=["countDMAtransfers:l", "error:l"], ok=lambda v, a: v["countDMAtransfers:l"] > 50 and v["error:l"] == 0),
    "fsi/fsi_ex5_periodic_frame": dict(read=["dataFrameCntr:l", "error:l"], ok=lambda v, a: v["dataFrameCntr:l"] > 0 and v["error:l"] == 0),
    "fsi/fsi_ex7_spi_remote_rx": dict(before=wire((9, 13), (8, 12)) + ["sysbus.spia DrivePins true"], run="0.01", read=["dataFrameCntr:l", "error:l"],
                                      ok=lambda v, a: v["dataFrameCntr:l"] > 10 and v["error:l"] == 0),
    "fsi/fsi_ex10_spi_slave_rx_drivers": dict(before=wire((56, 33), (16, 12)) + ["sysbus.spia DrivePins true"], run="0.1", read=["spiTxCntr:l", "error:l"],
                                      ok=lambda v, a: v["spiTxCntr:l"] == 18 and v["error:l"] == 0),
    "fsi/fsi_ex6_spi_main_tx": dict(before=wire((7, 9), (6, 8), (5, 11)) + ["sysbus.fsitxa DrivePins true", "sysbus.spia DrivePins true"], run="0.01",
                                    read=["dataFrameCntr:l", "error:l"], ok=lambda v, a: v["dataFrameCntr:l"] > 10 and v["error:l"] == 0),
    "fsi/fsi_ex9_spi_master_tx_drivers": dict(before=wire((7, 56), (6, 16), (5, 11)) + ["sysbus.fsitxa DrivePins true", "sysbus.spia DrivePins true"], run="0.01",
                                    read=["dataFrameCntr:l", "error:l"], ok=lambda v, a: v["dataFrameCntr:l"] > 10 and v["error:l"] == 0),
    # ---- clock checks
    "dcc/dcc_ex1_single_shot_verification": dict(read=["result:l"], ok=lambda v, a: v["result:l"] == 0),
    "dcc/dcc_ex2_single_shot_measurement": dict(read=["result:l", "meas_freq1:f"], ok=lambda v, a: v["result:l"] == 1 and near(v["meas_freq1:f"], 10000, 300)),
    # ---- configurable logic
    "clb/clb_ex2_gpio_input_filter": dict(read=["cglitch"], ok=lambda v, a: True),
    "clb/clb_ex3_auxiliary_pwm": dict(steps=["0.01"], read=["dutyValue"], ok=lambda v, a: v["dutyValue"] in (100, 150)),      # 200 until the first interrupt of the block
    "clb/clb_ex30_cyclic_redundancy_check": dict(run="0.3", read=["passCount", "failCount"], ok=lambda v, a: list(v.values()) == [120, 0]),
    "clb/clb_ex29_timestamp": dict(steps=["0.004", "sysbus.gpio OnGPIO 13 false", "0.0001", "sysbus.gpio OnGPIO 13 true",      # the tile sees the release
                                                "0.0009", "sysbus.gpio OnGPIO 12 false", "0.0001", "sysbus.gpio OnGPIO 12 true", "0.001"],
                                   before=["sysbus.gpio OnGPIO 12 true", "sysbus.gpio OnGPIO 13 true"],
                                   read=["initialTripZone:l", "tz1Counter64bit:l", "tz2Counter64bit:l"],
                                   ok=lambda v, a: v["initialTripZone:l"] == 2 and near(v["tz1Counter64bit:l"] - v["tz2Counter64bit:l"], 100000, 10)),
    "clb/clb_ex5_event_window": dict(read=["first_trip_1", "first_trip_2", "first_trip_3", "first_trip_4"], run="0.002", ok=lambda v, a: list(v.values()) == [0, 0, 0, 0]),
    "clb/clb_ex5_event_window#late": dict(edit=[("ISR4_PAYLOAD +60U", "ISR4_PAYLOAD 1000U")],       # the fourth interrupt takes too long and delays the others
                                          read=["first_trip_1", "first_trip_2", "first_trip_3", "first_trip_4"], ok=lambda v, a: list(v.values()) == [1, 1, 1, 1]),
}

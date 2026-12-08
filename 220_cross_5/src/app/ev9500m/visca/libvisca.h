/*
 * VISCA(tm) Camera Control Library
 * Copyright (C) 2002 Damien Douxchamps 
 *
 * Written by Damien Douxchamps <ddouxchamps@users.sf.net>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

#ifndef __LIBVISCA_H__
#define __LIBVISCA_H__

#if defined(_WIN32)||defined(WIN32)||defined(__WIN32__)||defined(_MSC_VER)
#  ifdef DLL_EXPORTS
#    define VISCA_API __declspec(dllexport)
#  else
#    define VISCA_API __declspec(dllimport)
#  endif
#  define VISCA_WIN
#else
#  define VISCA_API
#  define VISCA_POSIX
#endif

/**********************/
/* Message formatting */
/**********************/

#define VISCA_COMMAND                    0x01
#define VISCA_INQUIRY                    0x09
#define VISCA_TERMINATOR                 0xFF

#define VISCA_CATEGORY_INTERFACE         0x00
#define VISCA_CATEGORY_CAMERA1           0x04
#define VISCA_CATEGORY_PAN_TILTER        0x06
#define VISCA_CATEGORY_CAMERA2           0x07

/* Known Vendor IDs */
#define VISCA_VENDOR_SONY    0x0020

/* Known Model IDs. The manual can be taken from 
 * http://www.sony.net/Products/ISP/docu_soft/index.html
 */
#define VISCA_MODEL_IX47x    0x0401          /* from FCB-IX47, FCB-IX470 instruction list */
#define VISCA_MODEL_EX47xL   0x0402          /* from FCB-EX47L, FCB-EX470L instruction list */
#define VISCA_MODEL_IX10     0x0404          /* FCB-IX10, FCB-IX10P instruction list */

#define VISCA_MODEL_EX780    0x0411          /* from EX780S(P) tech-manual */

#define VISCA_MODEL_EX480A   0x0412          /* from EX48A/EX480A tech-manual */
#define VISCA_MODEL_EX480AP  0x0413
#define VISCA_MODEL_EX48A    0x0414
#define VISCA_MODEL_EX48AP   0x0414
#define VISCA_MODEL_EX45M    0x041E
#define VISCA_MODEL_EX45MCE  0x041F

#define VISCA_MODEL_IX47A    0x0418          /* from IX47A tech-manual */
#define VISCA_MODEL_IX47AP   0x0419
#define VISCA_MODEL_IX45A    0x041A
#define VISCA_MODEL_IX45AP   0x041B

#define VISCA_MODEL_IX10A    0x041C          /* from IX10A tech-manual */
#define VISCA_MODEL_IX10AP   0x041D

#define VISCA_MODEL_EX780B   0x0420          /* from EX78/EX780 tech-manual */
#define VISCA_MODEL_EX780BP  0x0421
#define VISCA_MODEL_EX78B    0x0422
#define VISCA_MODEL_EX78BP   0x0423

#define VISCA_MODEL_EX480B   0x0424          /* from EX48/EX480 tech-manual */
#define VISCA_MODEL_EX480BP  0x0425
#define VISCA_MODEL_EX48B    0x0426
#define VISCA_MODEL_EX48BP   0x0427

#define VISCA_MODEL_EX980S   0x042E          /* from EX98/EX980 tech-manual */
#define VISCA_MODEL_EX980SP  0x042F
#define VISCA_MODEL_EX980    0x0430
#define VISCA_MODEL_EX980P   0x0431

#define VISCA_MODEL_H10      0x044A	     /* from H10 tech-manual */


/* Commands/inquiries codes */
#define VISCA_POWER                      0x00
#define VISCA_DEVICE_INFO                0x02
#define VISCA_KEYLOCK                    0x17
#define VISCA_ID                         0x22
#define VISCA_ZOOM                       0x07
#define   VISCA_ZOOM_STOP                  0x00
#define   VISCA_ZOOM_TELE                  0x02
#define   VISCA_ZOOM_WIDE                  0x03
#define   VISCA_ZOOM_TELE_SPEED            0x20
#define   VISCA_ZOOM_WIDE_SPEED            0x30
#define VISCA_ZOOM_VALUE                 0x47
#define VISCA_ZOOM_FOCUS_VALUE           0x47
#define VISCA_DZOOM                      0x06
#define   VISCA_DZOOM_OFF                  0x03
#define   VISCA_DZOOM_ON                   0x02
#define VISCA_DZOOM_LIMIT                0x26 /* implemented for H10 */
#define   VISCA_DZOOM_1X                   0x00
#define   VISCA_DZOOM_1_5X                 0x01
#define   VISCA_DZOOM_2X                   0x02
#define   VISCA_DZOOM_4X                   0x03
#define   VISCA_DZOOM_8X                   0x04
#define   VISCA_DZOOM_12X                  0x05
#define VISCA_DZOOM_MODE                 0x36
#define   VISCA_DZOOM_COMBINE              0x00
#define   VISCA_DZOOM_SEPARATE             0x01
#define VISCA_FOCUS                      0x08
#define   VISCA_FOCUS_STOP                 0x00
#define   VISCA_FOCUS_FAR                  0x02
#define   VISCA_FOCUS_NEAR                 0x03
#define   VISCA_FOCUS_FAR_SPEED            0x20
#define   VISCA_FOCUS_NEAR_SPEED           0x30
#define VISCA_FOCUS_VALUE                0x48
#define VISCA_FOCUS_AUTO                 0x38
#define   VISCA_FOCUS_AUTO_ON              0x02
#define   VISCA_FOCUS_AUTO_OFF             0x03
#define   VISCA_FOCUS_AUTO_MAN             0x10
#define VISCA_FOCUS_ONE_PUSH             0x18
#define   VISCA_FOCUS_ONE_PUSH_TRIG        0x01
#define   VISCA_FOCUS_ONE_PUSH_INF         0x02
#define VISCA_FOCUS_AUTO_SENSE           0x58
#define   VISCA_FOCUS_AUTO_SENSE_HIGH      0x02
#define   VISCA_FOCUS_AUTO_SENSE_LOW       0x03
#define VISCA_FOCUS_NEAR_LIMIT           0x28

#define VISCA_AF_MODE                    0x57
#define   VISCA_AF_MODE_NORMAL_AF           0x00
#define   VISCA_AF_MODE_INTERVAL_AF         0x01
#define   VISCA_AF_MODE_ZOOM_TRIG_AF        0x02
#define VISCA_AF_MODE_ACTIVE_INTERV_TIME 0x27

/* ══════════════════════════════════════════════════════════════════════
 *  Именованные константы VISCA-команд и их параметров (в стиле libvisca).
 *  Числовые литералы в командах не используются — только эти имена.
 * ══════════════════════════════════════════════════════════════════════ */

/* Категории команд FCB-EV9500M (VISCA Command Packet, byte 2).
 * ВНИМАНИЕ: VISCA_CATEGORY_CAMERA2 из общего VISCA здесь равен 0x07,
 * но у EV9500M Spot Focus / Spot AWB находятся в категории 0x05. */
#define VISCA_CAT_CAMERA1                   0x04
#define VISCA_CAT_CAMERA2                   0x05

/* Универсальные значения On/Off для команд VISCA */
#define VISCA_ON_OFF_ON                     0x02
#define VISCA_ON_OFF_OFF                    0x03

/* Ведущий нулевой байт/nibble в составных параметрах VISCA */
#define VISCA_PARAM_BYTE_ZERO               0x00

/* Opcode-байты команд и инквайривов FCB-EV9500M, использованные в драйвере */
#define VISCA_OPCODE_GAMMA                  0x5B
#define VISCA_OPCODE_STABILIZER             0x34
#define VISCA_OPCODE_AUTO_ICR               0x51
#define VISCA_OPCODE_AUTO_ICR_THRESHOLD     0x21
#define VISCA_OPCODE_PICTURE_FLIP           0x66
#define VISCA_OPCODE_HLC                    0x14
#define VISCA_OPCODE_WB_MODE                0x35
#define VISCA_OPCODE_SPOT_AE_DISPLAY        0x16
#define VISCA_OPCODE_SPOT_AWB_DISPLAY       0x17
#define VISCA_OPCODE_DZOOM_POSITION         0x46
#define VISCA_OPCODE_SPOT_FOCUS_PARAM       0x69
#define VISCA_OPCODE_CONT_ZOOM_REPLY_MODE   0x69
#define VISCA_OPCODE_CONT_ZOOM_REPLY_INTERVAL 0x6A
#define VISCA_OPCODE_WD_VE_PARAMS           0x2D
#define VISCA_OPCODE_CONTRAST_ADJ           0x5D
#define VISCA_CONTRAST_ADJ_FIXED            0x01
#define VISCA_OPCODE_MEM_SAVE               0x23
#define VISCA_OPCODE_PRIVACY_PT_ANGLE       0x79
#define VISCA_OPCODE_PRIVACY_PTZ_MASK       0x7B
#define VISCA_OPCODE_NON_INTERLOCK_MASK     0x6F
#define VISCA_OPCODE_MD_WINDOW_SET          0x1D
#define VISCA_DISPLAY_SWITCH                0x10
#define VISCA_TITLE_SET1_PREFIX             0x10
#define VISCA_SPOT_AE_PARAM                 0x6A
#define VISCA_EX_EXP_STEP_MASK              0x7F

/* Значения параметров команд */
#define VISCA_FOCUS_MODE_VALUE_AUTO         0x02
#define VISCA_FOCUS_MODE_VALUE_MANUAL       0x03
#define VISCA_FOCUS_MODE_VALUE_TOGGLE       0x10

#define VISCA_GAMMA_MODE_STANDARD           0x00
#define VISCA_GAMMA_MODE_STRAIGHT           0x01

#define VISCA_STABILIZER_MODE_HOLD          0x00
#define VISCA_STABILIZER_MODE_ON            0x02
#define VISCA_STABILIZER_MODE_OFF           0x03

#define VISCA_AUTO_ICR_MODE_ON              0x02
#define VISCA_AUTO_ICR_MODE_OFF             0x03
#define VISCA_AUTO_ICR_MODE_ON_COLOR        0x04

#define VISCA_WB_MODE_SODIUM_OUTDOOR_AUTO   0x09

#define VISCA_AF_MODE_VALUE_NORMAL          0x00
#define VISCA_AF_MODE_VALUE_INTERVAL        0x01
#define VISCA_AF_MODE_VALUE_ZOOM_TRIG       0x02

#define VISCA_SPOT_FOCUS                 0x08
#define   VISCA_SPOT_FOCUS_ON               0x02
#define   VISCA_SPOT_FOCUS_OFF              0x03
#define VISCA_SPOT_FOCUS_SET_PARAM       0x69
#define VISCA_SPOT_FOCUS_DISPLAY         0x15
#define   VISCA_SPOT_FOCUS_DISPLAY_ON       0x02
#define   VISCA_SPOT_FOCUS_DISPLAY_OFF      0x03

#define VISCA_IR_CORR                    0x11
#define   VISCA_IR_CORR_STANDARD            0x00
#define   VISCA_IR_CORR_IR_LIGHT            0x01


#define VISCA_WB                         0x35
#define   VISCA_WB_AUTO                    0x00
#define   VISCA_WB_INDOOR                  0x01
#define   VISCA_WB_OUTDOOR                 0x02
#define   VISCA_WB_ONE_PUSH                0x03
#define   VISCA_WB_ATW                     0x04
#define   VISCA_WB_MANUAL                  0x05
#define VISCA_WB_TRIGGER                 0x10
#define   VISCA_WB_ONE_PUSH_TRIG           0x05

#define VISCA_SPOT_AWB                   0x09
#define   VISCA_SPOT_AWB_ON                0x02
#define   VISCA_SPOT_AWB_OFF               0x03
#define VISCA_SPOT_AWB_SET_PARAM         0x6B
#define VISCA_SPOT_AWB_DISPLAY           0x17
#define     VISCA_SPOT_AWB_DISPLAY_ON       0x02
#define     VISCA_SPOT_AWB_DISPLAY_OFF      0x03


#define VISCA_RGAIN                      0x03
#define   VISCA_RGAIN_RESET                 0x00
#define   VISCA_RGAIN_UP                    0x02
#define   VISCA_RGAIN_DOWN                  0x03
#define VISCA_RGAIN_VALUE                0x43

#define VISCA_BGAIN                      0x04
#define   VISCA_BGAIN_RESET                 0x00
#define   VISCA_BGAIN_UP                    0x02
#define   VISCA_BGAIN_DOWN                  0x03
#define VISCA_BGAIN_VALUE                0x44

#define VISCA_AUTO_EXP                   0x39
#define   VISCA_AUTO_EXP_FULL_AUTO         0x00
#define   VISCA_AUTO_EXP_MANUAL            0x03
#define   VISCA_AUTO_EXP_SHUTTER_PRIORITY  0x0A
#define   VISCA_AUTO_EXP_IRIS_PRIORITY     0x0B
#define   VISCA_AUTO_EXP_GAIN_PRIORITY     0x0C
#define   VISCA_AUTO_EXP_BRIGHT            0x0D
#define   VISCA_AUTO_EXP_SHUTTER_AUTO      0x1A
#define   VISCA_AUTO_EXP_IRIS_AUTO         0x1B
#define   VISCA_AUTO_EXP_GAIN_AUTO         0x1C

#define VISCA_SLOW_SHUTTER               0x5A
#define   VISCA_SLOW_SHUTTER_AUTO          0x02
#define   VISCA_SLOW_SHUTTER_MANUAL        0x03

#define VISCA_SHUTTER                    0x0A
#define   VISCA_SHUTTER_RESET              0x00
#define   VISCA_SHUTTER_UP                 0x02
#define   VISCA_SHUTTER_DOWN               0x03
#define VISCA_SHUTTER_DIRECT             0x4A

#define VISCA_SHUTTER_VALUE              0x4A
#define VISCA_IRIS                       0x0B
#define   VISCA_IRIS_RESET                 0x00
#define   VISCA_IRIS_UP                    0x02
#define   VISCA_IRIS_DOWN                  0x03
#define VISCA_IRIS_VALUE                 0x4B

#define VISCA_GAIN                       0x0C
#define   VISCA_GAIN_RESET                 0x00
#define   VISCA_GAIN_UP                    0x02
#define   VISCA_GAIN_DOWN                  0x03
#define VISCA_GAIN_VALUE                 0x4C
#define VISCA_GAIN_LIMIT                 0x2C

#define VISCA_BACKLIGHT_COMP             0x33
#define   VISCA_BACKLIGHT_ON               0x02
#define   VISCA_BACKLIGHT_OFF              0x03

#define VISCA_SPOT_AE                    0x59
#define   VISCA_SPOT_AE_ON                 0x02
#define   VISCA_SPOT_AE_OFF                0x03
#define VISCA_SPOT_AE_SET_PARAM          0x6A
#define VISCA_SPOT_AE_DISPLAY            0x16


#define VISCA_SPOT_AE_POSITION           0x29
#define VISCA_VE                         0x3D
#define   VISCA_VE_ON                      0x06
#define   VISCA_VE_OFF                     0x03
#define VISCA_VE_SET_PARAM               0x2D

#define VISCA_WD                         0x3D
#define   VISCA_WD_ON                      0x02
#define   VISCA_WD_OFF                     0x03
#define VISCA_WD_SET_PARAM               0x2D

#define VISCA_DEFOG                        0x37
#define   VISCA_DEFOG_ON                   0x02
#define     VISCA_DEFOG_LVL_1              0x01
#define     VISCA_DEFOG_LVL_2              0x02
#define     VISCA_DEFOG_LVL_3              0x03
#define   VISCA_DEFOG_OFF                   0x03

#define VISCA_APERTURE                   0x02
#define   VISCA_APERTURE_RESET             0x00
#define   VISCA_APERTURE_UP                0x02
#define   VISCA_APERTURE_DOWN              0x03
#define VISCA_APERTURE_VALUE             0x42

#define VISCA_NR                         0x53

#define VISCA_GAMMA                      0x5B

#define VISCA_HIGHSENS                   0x5E
#define   VISCA_HIGHSENS_ON                0x02
#define   VISCA_HIGHSENS_OFF               0x03


#define VISCA_BRIGHT                     0x0D
#define VISCA_BRIGHT_VALUE               0x4D
#define VISCA_EXP_COMP                   0x0E
#define VISCA_EXP_COMP_POWER             0x3E
#define VISCA_EXP_COMP_VALUE             0x4E

#define VISCA_MIRROR                     0x61
#define   VISCA_MIRROR_ON                  0x02
#define   VISCA_MIRROR_OFF                 0x03

#define VISCA_FREEZE                     0x62
#define   VISCA_FREEZE_ON                  0x02
#define   VISCA_FREEZE_OFF                 0x03

#define VISCA_PICTURE_EFFECT             0x63
#define   VISCA_PICTURE_EFFECT_OFF         0x00
#define   VISCA_PICTURE_EFFECT_PASTEL      0x01
#define   VISCA_PICTURE_EFFECT_NEGATIVE    0x02
#define   VISCA_PICTURE_EFFECT_SEPIA       0x03
#define   VISCA_PICTURE_EFFECT_BW          0x04
#define   VISCA_PICTURE_EFFECT_SOLARIZE    0x05
#define   VISCA_PICTURE_EFFECT_MOSAIC      0x06
#define   VISCA_PICTURE_EFFECT_SLIM        0x07
#define   VISCA_PICTURE_EFFECT_STRETCH     0x08

#define VISCA_MIN_SHUTTER                0x12
#define   VISCA_MIN_SHUTTER_ON             0x02
#define   VISCA_MIN_SHUTTER_OFF            0x03
#define VISCA_MIN_SHUTTER_LIMIT          0x13

#define VISCA_FLIP                       0x66
#define   VISCA_FLIP_ON                    0x02
#define   VISCA_FLIP_OFF                   0x03
//ICR
#define VISCA_ZERO_LUX                   0x01
#define   VISCA_ZERO_LUX_ON                0x02
#define   VISCA_ZERO_LUX_OFF               0x03
//AutoICR
#define VISCA_AUTO_ZERO_LUX              0x51
#define   VISCA_AUTO_ZERO_LUX_ON           0x02
#define   VISCA_AUTO_ZERO_LUX_ON_COLOR     0x04
#define   VISCA_AUTO_ZERO_LUX_OFF          0x03
#define VISCA_AUTO_ZERO_LUX_TH           0x21

#define VISCA_AUTO_ZERO_LUX_ALARM        0x31
#define   VISCA_AUTO_ZERO_LUX_ALARM_ON     0x02
#define   VISCA_AUTO_ZERO_LUX_ALARM_OFF    0x03

#define VISCA_CAM_STABILIZER             0x34
#define   VISCA_CAM_STABILIZER_ON         0x02
#define   VISCA_CAM_STABILIZER_OFF        0x03

#define VISCA_MEMORY                     0x3F
#define   VISCA_MEMORY_RESET               0x00
#define   VISCA_MEMORY_SET                 0x01
#define   VISCA_MEMORY_RECALL              0x02
#define     VISCA_MEMORY_0                   0x00
#define     VISCA_MEMORY_1                   0x01
#define     VISCA_MEMORY_2                   0x02
#define     VISCA_MEMORY_3                   0x03
#define     VISCA_MEMORY_4                   0x04
#define     VISCA_MEMORY_5                   0x05
#define     VISCA_MEMORY_CUSTOM              0x7F


#define VISCA_DISPLAY                    0x15
#define   VISCA_DISPLAY_ON                  0x02
#define   VISCA_DISPLAY_OFF                 0x03
#define   VISCA_DISPLAY_TOGGLE              0x10

#define VISCA_MUTE                       0x75
#define   VISCA_MUTE_ON                     0x02
#define   VISCA_MUTE_OFF                    0x03
#define   VISCA_MUTE_ONOFF                  0x10
#define VISCA_MUTE                       0x75
#define VISCA_PRIV_ZONE_SET_MASK         0x76
#define VISCA_PRIV_ZONE_DISPLAY          0x77
#define VISCA_PRIV_ZONE_MASK_COLOUR      0x78
#define VISCA_PRIV_ZONE_PAN_TILT_ANGLE   0x79
#define VISCA_PRIV_ZONE_PTZ_MASK         0x7B
#define VISCA_PRIV_ZONE_NON_INTL_MASK    0x6F
#define VISCA_PRIV_ZONE_CENTER_LINE      0x7C
#define   VISCA_PRIV_ZONE_CENTER_LINE_OFF   0x03
#define   VISCA_PRIV_ZONE_CENTER_LINE_ON    0x04

#define VISCA_MD                         0x1B
#define   VISCA_MD_ON                       0x02
#define   VISCA_MD_OFF                      0x03
#define VISCA_MD_FUNCTION_SET            0x1C
#define VISCA_MD_WINDOW_SET              0x1C

#define VISCA_CONT_ZOOM_POS_REPLY        0x69
#define   VISCA_CONT_ZOOM_POS_REPLY_ON      0x02
#define   VISCA_CONT_ZOOM_POS_REPLY_OFF     0x03
#define VISCA_CONT_ZOOM_POS_INTERVAL     0x6A

#define VISCA_CONT_FOCUS_POS_REPLY       0x16
#define   VISCA_CONT_FOCUS_POS_REPLY_ON     0x02
#define   VISCA_CONT_FOCUS_POS_REPLY_OFF    0x03
#define VISCA_CONT_FOCUS_POS_INTERVAL    0x1A

#define VISCA_CHROMA_SUPRESS             0x5F
#define VISCA_COLOR_GAIN_VALUE           0x49
#define VISCA_COLOR_HUE_VALUE            0x4F
#define VISCA_GAMMA_OFFSET_VALUE         0x1E


#define VISCA_EX_EXP_COMP                0x1F
#define   VISCA_EX_EXP_COMP_1B              0x0E
#define     VISCA_EX_EXP_COMP_RESET            0x00
#define     VISCA_EX_EXP_COMP_UP               0x02
#define     VISCA_EX_EXP_COMP_DOWN             0x03
#define   VISCA_EX_EXP_COMP_DIRECT          0x4E


#define VISCA_EX_APERTURE                0x1F
#define   VISCA_EX_APERTURE_1B              0x02
#define      VISCA_EX_APERTURE_RESET           0x00
#define      VISCA_EX_APERTURE_UP              0x02
#define      VISCA_EX_APERTURE_DOWN            0x03
#define   VISCA_EX_APERTURE_DIRECT          0x42

#define   VISCA_EX_AUTO_ZERO_LUX         0x1F
#define     VISCA_EX_AUTO_ZERO_LUX_1B      0x21
#define       VISCA_EX_AUTO_ZERO_TH_OFF_LEVEL 0x00
#define       VISCA_EX_AUTO_ZERO_TH_ON_LEVEL  0x01

#define   VISCA_EX_COLOR_GAIN_VALUE      0x1F
#define     VISCA_EX_COLOR_GAIN_VALUE_1B    0x49
#define   VISCA_EX_COLOR_HUE_VALUE       0x1F
#define     VISCA_EX_COLOR_HUE_VALUE_1B     0x4F
#define   VISCA_HLC_MASK_LEVEL           0x14

#define   VISCA_FLICKER_REDUCTION        0x32
#define     VISCA_FLICKER_REDUCTION_ON      0x02
#define     VISCA_FLICKER_REDUCTION_OFF     0x03

#define VISCA_IR_LED                     0x31
#define VISCA_WIDE_MODE                  0x60
#define   VISCA_WIDE_MODE_OFF              0x00
#define   VISCA_WIDE_MODE_CINEMA           0x01
#define   VISCA_WIDE_MODE_16_9             0x02

#define VISCA_DIGITAL_EFFECT             0x64
#define   VISCA_DIGITAL_EFFECT_OFF         0x00
#define   VISCA_DIGITAL_EFFECT_STILL       0x01
#define   VISCA_DIGITAL_EFFECT_FLASH       0x02
#define   VISCA_DIGITAL_EFFECT_LUMI        0x03
#define   VISCA_DIGITAL_EFFECT_TRAIL       0x04
#define VISCA_DIGITAL_EFFECT_LEVEL       0x65


#define VISCA_DATE_TIME_SET              0x70
#define VISCA_DATE_DISPLAY               0x71
#define VISCA_TIME_DISPLAY               0x72
#define VISCA_TITLE_DISPLAY              0x74
#define   VISCA_TITLE_DISPLAY_CLEAR        0x00
#define   VISCA_TITLE_DISPLAY_ON           0x02
#define   VISCA_TITLE_DISPLAY_OFF          0x03
#define VISCA_TITLE_SET                  0x73
#define   VISCA_TITLE_SET_PARAMS           0x00
#define   VISCA_TITLE_SET_PART1            0x01
#define   VISCA_TITLE_SET_PART2            0x02
#define VISCA_IRRECEIVE                   0x08
#define   VISCA_IRRECEIVE_ON              0x02
#define   VISCA_IRRECEIVE_OFF             0x03
#define   VISCA_IRRECEIVE_ONOFF           0x10
#define VISCA_PT_DRIVE                     0x01
#define   VISCA_PT_DRIVE_HORIZ_LEFT        0x01
#define   VISCA_PT_DRIVE_HORIZ_RIGHT       0x02
#define   VISCA_PT_DRIVE_HORIZ_STOP        0x03
#define   VISCA_PT_DRIVE_VERT_UP           0x01
#define   VISCA_PT_DRIVE_VERT_DOWN         0x02
#define   VISCA_PT_DRIVE_VERT_STOP         0x03
#define VISCA_PT_ABSOLUTE_POSITION         0x02
#define VISCA_PT_RELATIVE_POSITION         0x03
#define VISCA_PT_HOME                      0x04
#define VISCA_PT_RESET                     0x05
#define VISCA_PT_LIMITSET                  0x07
#define   VISCA_PT_LIMITSET_SET            0x00
#define   VISCA_PT_LIMITSET_CLEAR          0x01
#define     VISCA_PT_LIMITSET_SET_UR       0x01
#define     VISCA_PT_LIMITSET_SET_DL       0x00
#define VISCA_PT_DATASCREEN                0x06
#define   VISCA_PT_DATASCREEN_ON           0x02
#define   VISCA_PT_DATASCREEN_OFF          0x03
#define   VISCA_PT_DATASCREEN_ONOFF        0x10

#define VISCA_PT_VIDEOSYSTEM_INQ           0x23
#define VISCA_PT_MODE_INQ                  0x10
#define VISCA_PT_MAXSPEED_INQ              0x11
#define VISCA_PT_POSITION_INQ              0x12
#define VISCA_PT_DATASCREEN_INQ            0x06
#define VISCA_TEMPERATURE_INQ              0x68
#define VISCA_CONTRAST                     0x5D


/**************************/
/* DIRECT REGISTER ACCESS */
/**************************/

#define VISCA_REGISTER_VALUE              0x24

#define VISCA_REGISTER_VISCA_BAUD          0x00
#define VISCA_REGISTER_BD9600               0x00
#define VISCA_REGISTER_BD19200              0x01
#define VISCA_REGISTER_BD38400              0x02

/* FCB-H10: Video Standard */
#define VISCA_REGISTER_VIDEO_SIGNAL        0x70

#define VISCA_REGISTER_VIDEO_1080I_60       0x01
#define VISCA_REGISTER_VIDEO_720P_60        0x02
#define VISCA_REGISTER_VIDEO_D1_CROP_60     0x03
#define VISCA_REGISTER_VIDEO_D1_SQ_60       0x04

#define VISCA_REGISTER_VIDEO_1080I_50       0x11
#define VISCA_REGISTER_VIDEO_720P_50        0x12
#define VISCA_REGISTER_VIDEO_D1_CROP_50     0x13
#define VISCA_REGISTER_VIDEO_D1_SQ_50       0x14


/*****************/
/* D30/D31 CODES */
/*****************/
#define VISCA_WIDE_CON_LENS		   0x26
#define   VISCA_WIDE_CON_LENS_SET          0x00

#define VISCA_AT_MODE                      0x01
#define   VISCA_AT_ONOFF                   0x10
#define VISCA_AT_AE                        0x02
#define VISCA_AT_AUTOZOOM                  0x03
#define VISCA_ATMD_FRAMEDISPLAY            0x04
#define VISCA_AT_FRAMEOFFSET               0x05
#define VISCA_ATMD_STARTSTOP               0x06
#define VISCA_AT_CHASE                     0x07
#define   VISCA_AT_CHASE_NEXT              0x10

#define VISCA_MD_MODE                      0x08
#define   VISCA_MD_ONOFF                   0x10
#define VISCA_MD_FRAME                     0x09
#define VISCA_MD_DETECT                    0x0A

#define VISCA_MD_ADJUST                    0x00
#define   VISCA_MD_ADJUST_YLEVEL           0x0B
#define   VISCA_MD_ADJUST_HUELEVEL         0x0C
#define   VISCA_MD_ADJUST_SIZE             0x0D
#define   VISCA_MD_ADJUST_DISPTIME         0x0F
#define   VISCA_MD_ADJUST_REFTIME          0x0B
#define   VISCA_MD_ADJUST_REFMODE          0x10

#define VISCA_AT_ENTRY                     0x15
#define VISCA_AT_LOSTINFO                  0x20
#define VISCA_MD_LOSTINFO                  0x21
#define VISCA_ATMD_LOSTINFO1               0x20
#define VISCA_ATMD_LOSTINFO2               0x07

#define VISCA_MD_MEASURE_MODE_1            0x27
#define VISCA_MD_MEASURE_MODE_2            0x28

#define VISCA_ATMD_MODE                    0x22
#define VISCA_AT_MODE_QUERY                0x23
#define VISCA_MD_MODE_QUERY                0x24
#define VISCA_MD_REFTIME_QUERY             0x11
#define VISCA_AT_POSITION                  0x20
#define VISCA_MD_POSITION                  0x21

/***************/
/* ERROR CODES */
/***************/

/* these two are defined by me, not by the specs. */
#define VISCA_SUCCESS                    0x00
#define VISCA_FAILURE                    0xFF
#define VISCA_TIMEOUT                    0xFE

/* specs errors: */
#define VISCA_ERROR_MESSAGE_LENGTH       0x01
#define VISCA_ERROR_SYNTAX               0x02
#define VISCA_ERROR_CMD_BUFFER_FULL      0x03
#define VISCA_ERROR_CMD_CANCELLED        0x04
#define VISCA_ERROR_NO_SOCKET            0x05
#define VISCA_ERROR_CMD_NOT_EXECUTABLE   0x41

/* Generic definitions */
#define VISCA_ON                         0x02
#define VISCA_OFF                        0x03
#define VISCA_RESET                      0x00
#define VISCA_UP                         0x02
#define VISCA_DOWN                       0x03

/* response types */
#define VISCA_RESPONSE_CLEAR             0x40
#define VISCA_RESPONSE_ADDRESS           0x30
#define VISCA_RESPONSE_ACK               0x40
#define VISCA_RESPONSE_COMPLETED         0x50
#define VISCA_RESPONSE_ERROR             0x60


/* VE / WDR */
#define VISCA_VE                         0x3D
#define   VISCA_VE_ON                       0x06
#define   VISCA_VE_OFF                      0x03
#define   VISCA_WD_ON                       0x02
#define VISCA_VE_SET_PARAM                 0x2D

/* AE Response */
#define VISCA_AE_RESPONSE                  0x5D

/* Focus Trace */
#define VISCA_REGISTER_FOCUS_TRACE         0x54
#define   VISCA_FOCUS_TRACE_OFF             0x00
#define   VISCA_FOCUS_TRACE_ON              0x01

/* Spot Light Avoidance */
#define VISCA_REGISTER_SPOT_LIGHT_AVOID    0x20

/* StableZoom register */
#define VISCA_REGISTER_STABLEZOOM          0x53

/* Wide / Tele Limit registers */
#define VISCA_REGISTER_WIDE_LIMIT          0x50
#define VISCA_REGISTER_TELE_LIMIT          0x51

/* D-Zoom Max register */
#define VISCA_REGISTER_DZOOM_MAX           0x52

/* Stabilizer Level (special category) */
#define VISCA_CATEGORY_SPECIAL             0x7E

/* Privacy Zone */
#define VISCA_PRIVACY_MASK                 0x76
#define VISCA_PRIVACY_DISPLAY              0x77
#define VISCA_PRIVACY_COLOR                0x78
#define VISCA_PRIVACY_PANTILT              0x79
#define VISCA_PRIVACY_PTZ                  0x7B
#define VISCA_PRIVACY_NON_INTERLOCK        0x6F

/* Lens Initialize */
#define VISCA_LENS_INIT                    0x19

/* AF Full Scan One Push */
#define VISCA_AF_FULL_SCAN                 0x03

/* Cancel command */
#define VISCA_CANCEL                       0x20

/* Block Inquiry codes */
#define VISCA_BLOCK_LENS_CTRL              0x00
#define VISCA_BLOCK_CAM_CTRL               0x01
#define VISCA_BLOCK_OTHER                  0x02
#define VISCA_BLOCK_EXT1                   0x03
#define VISCA_BLOCK_EXT2                   0x04
#define VISCA_BLOCK_EXT3                   0x05

#ifdef __cplusplus
extern "C" {
#endif

#ifdef VISCA_WIN

#include <windows.h>

/* timeout in us */
#define VISCA_SERIAL_WAIT              100000

/* size of the local packet buffer */
#define VISCA_INPUT_BUFFER_SIZE          1024

/* This is the interface for the Windows platform.
 */
typedef struct _VISCA_interface
{
  // RS232 data:
  HANDLE port_fd;
  int baud;

  // VISCA data:
  int address;
  int broadcast;

  // RS232 input buffer
  unsigned char ibuf[VISCA_INPUT_BUFFER_SIZE];
  int bytes;
  int type;

  // Код ошибки из последнего ответа камеры (ibuf[2] при VISCA_RESPONSE_ERROR).
  // 0 — ошибок не было. Возвращаемый код VISCA_SUCCESS при этом не меняется
  // ради совместимости со старыми вызывающими.
  unsigned char last_error;
} VISCAInterface_t;

#ifdef _MSC_VER
typedef unsigned __int8 uint8_t;
typedef unsigned __int16 uint16_t;
typedef unsigned __int32 uint32_t;

typedef __int16 int16_t;

#  include <crtdbg.h>
#else
#  include <stdint.h>
#  ifndef _RPTF0
#    define _RPTF0(rptno,msg)
#  endif
#  ifndef _RPTF1
#    define _RPTF1(rptno,msg,arg1)
#  endif
#  ifndef _RPTF3
#    define _RPTF3(rptno,msg,arg1,arg2,arg3)
#  endif
#  ifndef _CRT_WARN
#    define _CRT_WARN
#  endif
#endif /* _MSC_VER */

#elif __AVR__

#include "v24.h"

/* timeout in us */
#define VISCA_SERIAL_WAIT              100000

/* size of the local packet buffer */
#define VISCA_INPUT_BUFFER_SIZE            32

/* This is the interface for the AVR platform.
 */
typedef struct _VISCA_interface
{
	// RS232 data:
	v24_port_t port_fd;

	// VISCA data:
	int address;
	int broadcast;

	// RS232 input buffer
	unsigned char ibuf[VISCA_INPUT_BUFFER_SIZE];
	int bytes;
	int type;
	unsigned char last_error;
} VISCAInterface_t;

#else

#include <termios.h>
#include <stdint.h>

/* timeout in us */
#define VISCA_SERIAL_WAIT              100000

/* size of the local packet buffer */
#define VISCA_INPUT_BUFFER_SIZE          1024

/* This is the interface for the POSIX platform.
 */
typedef struct _VISCA_interface
{
  // RS232 data:
  int port_fd;
  struct termios options;
  uint32_t baud;

  // VISCA data:
  uint32_t address;
  uint32_t broadcast;

  // RS232 input buffer
  unsigned char ibuf[VISCA_INPUT_BUFFER_SIZE];
  uint32_t bytes;
  uint32_t type;
  unsigned char last_error;   // ibuf[2] из ответа VISCA_RESPONSE_ERROR, 0 = нет ошибки

} VISCAInterface_t;

#endif

/* INTERFACE STRUCTURE -- this is only a forward declaration to the
 * structure. We declare a pointer to hide the platform specific code.
 */
typedef struct _VISCA_interface *pVISCAInterface_t;


/* CAMERA STRUCTURE */
typedef struct _VISCA_camera
{
  // VISCA data:
  int address;
  
  // camera info:
  uint32_t vendor;
  uint32_t model;
  uint32_t rom_version;
  uint32_t socket_num;

} VISCACamera_t;


/* TITLE STRUCTURE */
typedef struct _VISCA_title
{
  uint32_t vposition;
  uint32_t hposition;
  uint32_t color;
  uint32_t blink;
  unsigned char title[20];

} VISCATitleData_t;

typedef struct _VISCA_packet
{
  unsigned char bytes[32];
  uint32_t length;
} VISCAPacket_t;

/* GENERAL FUNCTIONS */

VISCA_API uint32_t
VISCA_set_address(VISCAInterface_t *iface, int *camera_num);

VISCA_API uint32_t
VISCA_clear(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_get_camera_info(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
_VISCA_write_packet_data(VISCAInterface_t *iface, VISCACamera_t *camera, VISCAPacket_t *packet);

VISCA_API uint32_t
_VISCA_send_packet(VISCAInterface_t *iface, VISCACamera_t *camera, VISCAPacket_t *packet);

VISCA_API uint32_t
_VISCA_get_packet(VISCAInterface_t *iface);

VISCA_API uint32_t
VISCA_open_serial(VISCAInterface_t *iface, const char *device_name, uint32_t baudrate);

VISCA_API uint32_t
VISCA_unread_bytes(VISCAInterface_t *iface, unsigned char *buffer, uint32_t *buffer_size);

VISCA_API uint32_t
VISCA_close_serial(VISCAInterface_t *iface);

/* COMMANDS */

VISCA_API uint32_t
VISCA_set_power(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_get_info(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_keylock(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_camera_id(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t id);

VISCA_API uint32_t
VISCA_set_zoom_tele(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_zoom_wide(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_zoom_stop(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_zoom_tele_speed(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t speed);

VISCA_API uint32_t
VISCA_set_zoom_wide_speed(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t speed);

VISCA_API uint32_t
VISCA_set_zoom_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t zoom);

VISCA_API uint32_t
VISCA_set_zoom_and_focus_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t zoom, uint32_t focus);

VISCA_API uint32_t
VISCA_set_dzoom(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t power);

VISCA_API uint32_t
VISCA_set_dzoom_limit(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t limit);

VISCA_API uint32_t
VISCA_set_dzoom_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t power);

VISCA_API uint32_t
VISCA_set_focus_far(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_focus_near(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_focus_stop(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_focus_far_speed(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t speed);

VISCA_API uint32_t
VISCA_set_focus_near_speed(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t speed);

VISCA_API uint32_t
VISCA_set_focus_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t focus);

VISCA_API uint32_t
VISCA_set_focus_auto(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

// Режим фокуса FCB-EV9500M (CAM_Focus, 8x 01 04 38 pp FF):
//   Auto    = VISCA_FOCUS_AUTO_ON  (0x02)
//   Manual  = VISCA_FOCUS_AUTO_OFF (0x03) — это и есть "АФ выключен"
//   Toggle  = VISCA_FOCUS_AUTO_MAN (0x10)
VISCA_API uint32_t
VISCA_set_focus_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t mode);

VISCA_API uint32_t
VISCA_set_focus_mode_auto(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_focus_mode_manual(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_focus_mode_toggle(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_focus_one_push(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_focus_infinity(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_focus_autosense_high(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_focus_autosense_low(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_focus_near_limit(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t limit);

VISCA_API uint32_t
VISCA_set_whitebal_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t mode);

VISCA_API uint32_t
VISCA_set_whitebal_one_push(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_rgain_up(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_rgain_down(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_rgain_reset(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_rgain_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t value);

VISCA_API uint32_t
VISCA_set_bgain_up(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_bgain_down(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_bgain_reset(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_bgain_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t value);

VISCA_API uint32_t
VISCA_set_shutter_up(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_shutter_down(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_shutter_reset(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_shutter_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t value);

VISCA_API uint32_t
VISCA_set_iris_up(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_iris_down(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_iris_reset(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_iris_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t value);

VISCA_API uint32_t
VISCA_set_gain_up(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_gain_down(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_gain_reset(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_gain_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t value);

VISCA_API uint32_t
VISCA_set_bright_up(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_bright_down(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_bright_reset(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_bright_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t value);

VISCA_API uint32_t
VISCA_set_aperture_up(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_aperture_down(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_aperture_reset(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_aperture_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t value);

VISCA_API uint32_t
VISCA_set_exp_comp_up(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_exp_comp_down(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_exp_comp_reset(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_exp_comp_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t value);

VISCA_API uint32_t
VISCA_set_exp_comp_power(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_auto_exp_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t mode);

VISCA_API uint32_t
VISCA_set_slow_shutter_auto(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_backlight_comp(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_zero_lux_shot(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_ir_led(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_wide_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t mode);

VISCA_API uint32_t
VISCA_set_mirror(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_freeze(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_picture_effect(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t mode);

VISCA_API uint32_t
VISCA_set_digital_effect(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t mode);

VISCA_API uint32_t
VISCA_set_digital_effect_level(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t level);

VISCA_API uint32_t
VISCA_memory_set(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t channel);

VISCA_API uint32_t
VISCA_memory_recall(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t channel);

VISCA_API uint32_t
VISCA_memory_reset(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t channel);

VISCA_API uint32_t
VISCA_set_display(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_date_time(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t year, uint32_t month, uint32_t day, uint32_t hour, uint32_t minute);

VISCA_API uint32_t
VISCA_set_date_display(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_time_display(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_title_display(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_title_clear(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_title_params(VISCAInterface_t *iface, VISCACamera_t *camera, VISCATitleData_t *title);

VISCA_API uint32_t
VISCA_set_title(VISCAInterface_t *iface, VISCACamera_t *camera, VISCATitleData_t *title);

VISCA_API uint32_t
VISCA_set_irreceive_on(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_irreceive_off(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_irreceive_onoff(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_contrast_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t value);

/*  pan_speed should be in the range 01 - 18.
    tilt_speed should be in the range 01 - 14 */

VISCA_API uint32_t
VISCA_set_pantilt_up(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t pan_speed, uint32_t tilt_speed);

VISCA_API uint32_t
VISCA_set_pantilt_down(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t pan_speed, uint32_t tilt_speed);

VISCA_API uint32_t
VISCA_set_pantilt_left(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t pan_speed, uint32_t tilt_speed);

VISCA_API uint32_t
VISCA_set_pantilt_right(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t pan_speed, uint32_t tilt_speed);

VISCA_API uint32_t
VISCA_set_pantilt_upleft(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t pan_speed, uint32_t tilt_speed);

VISCA_API uint32_t
VISCA_set_pantilt_upright(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t pan_speed, uint32_t tilt_speed);

VISCA_API uint32_t
VISCA_set_pantilt_downleft(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t pan_speed, uint32_t tilt_speed);

VISCA_API uint32_t
VISCA_set_pantilt_downright(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t pan_speed, uint32_t tilt_speed);

VISCA_API uint32_t
VISCA_set_pantilt_stop(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t pan_speed, uint32_t tilt_speed);

/*  pan_speed should be in the range 01 - 18.
    tilt_speed should be in the range 01 - 14
    pan_position should be in the range -880 - 880 (0xFC90 - 0x370) 
    tilt_position should be in range -300 - 300 (0xFED4 - 0x12C)  */
VISCA_API uint32_t
VISCA_set_pantilt_absolute_position(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t pan_speed, uint32_t tilt_speed, int pan_position, int tilt_position);

VISCA_API uint32_t
VISCA_set_pantilt_relative_position(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t pan_speed, uint32_t tilt_speed, int pan_position, int tilt_position);

VISCA_API uint32_t
VISCA_set_pantilt_home(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_pantilt_reset(VISCAInterface_t *iface, VISCACamera_t *camera);

/*  pan_limit should be in the range -880 - 880 (0xFC90 - 0x370) 
    tilt_limit should be in range -300 - 300 (0xFED4 - 0x12C)  */
VISCA_API uint32_t
VISCA_set_pantilt_limit_upright(VISCAInterface_t *iface, VISCACamera_t *camera, int pan_limit, int tilt_limit);

VISCA_API uint32_t
VISCA_set_pantilt_limit_downleft(VISCAInterface_t *iface, VISCACamera_t *camera, int pan_limit, int tilt_limit);

VISCA_API uint32_t
VISCA_set_pantilt_limit_downleft_clear(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_pantilt_limit_upright_clear(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_datascreen_on(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_datascreen_off(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_datascreen_onoff(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_spot_ae_on(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_spot_ae_off(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_spot_ae_position(VISCAInterface_t *iface, VISCACamera_t *camera,
                            uint8_t x1, uint8_t y1, uint8_t x2, uint8_t y2);

/* INQUIRIES */

VISCA_API uint32_t
VISCA_get_power(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *power);

VISCA_API uint32_t
VISCA_get_dzoom(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *power);

VISCA_API uint32_t
VISCA_get_dzoom_limit(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);

VISCA_API uint32_t
VISCA_get_zoom_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *value);

VISCA_API uint32_t
VISCA_get_focus_auto(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *power);

VISCA_API uint32_t
VISCA_get_focus_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *value);

VISCA_API uint32_t
VISCA_get_focus_auto_sense(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *mode);

VISCA_API uint32_t
VISCA_get_focus_near_limit(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *value);

VISCA_API uint32_t
VISCA_get_whitebal_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *mode);

VISCA_API uint32_t
VISCA_get_rgain_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *value);

VISCA_API uint32_t
VISCA_get_bgain_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *value);

VISCA_API uint32_t
VISCA_get_auto_exp_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *mode);

VISCA_API uint32_t
VISCA_get_slow_shutter_auto(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *mode);

VISCA_API uint32_t
VISCA_get_shutter_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *value);

VISCA_API uint32_t
VISCA_get_iris_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *value);

VISCA_API uint32_t
VISCA_get_gain_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *value);

VISCA_API uint32_t
VISCA_get_bright_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *value);

VISCA_API uint32_t
VISCA_get_exp_comp_power(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *power);

VISCA_API uint32_t
VISCA_get_exp_comp_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *value);

VISCA_API uint32_t
VISCA_get_backlight_comp(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *power);

VISCA_API uint32_t
VISCA_get_aperture_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *value);

VISCA_API uint32_t
VISCA_get_zero_lux_shot(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *power);

VISCA_API uint32_t
VISCA_get_ir_led(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *power);

VISCA_API uint32_t
VISCA_get_wide_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *mode);

VISCA_API uint32_t
VISCA_get_mirror(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *power);

VISCA_API uint32_t
VISCA_get_freeze(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *power);

VISCA_API uint32_t
VISCA_get_picture_effect(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *mode);

VISCA_API uint32_t
VISCA_get_digital_effect(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *mode);

VISCA_API uint32_t
VISCA_get_digital_effect_level(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *value);

VISCA_API uint32_t
VISCA_get_memory(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *channel);

VISCA_API uint32_t
VISCA_get_display(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *power);

VISCA_API uint32_t
VISCA_get_id(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *id);

VISCA_API uint32_t
VISCA_get_videosystem(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *system);

VISCA_API uint32_t
VISCA_get_pantilt_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *status);

VISCA_API uint32_t
VISCA_get_pantilt_maxspeed(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *max_pan_speed, uint8_t *max_tilt_speed);

VISCA_API uint32_t
VISCA_get_pantilt_position(VISCAInterface_t *iface, VISCACamera_t *camera, int16_t *pan_position, int16_t *tilt_position);

VISCA_API uint32_t
VISCA_get_datascreen(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *status);

/* SPECIAL FUNCTIONS FOR D30/31 */
VISCA_API uint32_t
VISCA_set_wide_con_lens(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_at_mode_onoff(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_at_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_at_ae_onoff(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_at_ae(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_at_autozoom_onoff(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_at_autozoom(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_atmd_framedisplay_onoff(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_atmd_framedisplay(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_at_frameoffset_onoff(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_at_frameoffset(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_atmd_startstop(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_at_chase(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_at_chase_next(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_md_mode_onoff(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_md_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

// Устаревший вариант: шлёт opcode 0x09, которого нет в Command List EV9500M.
// Для CAM_MD Window Set (01 04 1D ...) использовать VISCA_set_md_window().
VISCA_API uint32_t
VISCA_set_md_frame(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_md_detect(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_at_entry(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_at_lostinfo(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_md_lostinfo(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_md_adjust_ylevel(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_md_adjust_huelevel(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_md_adjust_size(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_md_adjust_disptime(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_md_adjust_refmode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_md_adjust_reftime(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_md_measure_mode1_onoff(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_md_measure_mode1(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_set_md_measure_mode2_onoff(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_md_measure_mode2(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);

VISCA_API uint32_t
VISCA_get_keylock(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *power);

VISCA_API uint32_t
VISCA_get_wide_con_lens(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *power);

VISCA_API uint32_t
VISCA_get_atmd_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *power);

VISCA_API uint32_t
VISCA_get_at_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *value);

VISCA_API uint32_t
VISCA_get_at_entry(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *power);

VISCA_API uint32_t
VISCA_get_md_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *value);

VISCA_API uint32_t
VISCA_get_md_ylevel(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *power);

VISCA_API uint32_t
VISCA_get_md_huelevel(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *power);

VISCA_API uint32_t
VISCA_get_md_size(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *power);

VISCA_API uint32_t
VISCA_get_md_disptime(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *power);

VISCA_API uint32_t
VISCA_get_md_refmode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *power);

VISCA_API uint32_t
VISCA_get_md_reftime(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *power);

VISCA_API uint32_t
VISCA_get_at_obj_pos(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *xpos, uint8_t *ypos, uint8_t *status);

VISCA_API uint32_t
VISCA_get_md_obj_pos(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *xpos, uint8_t *ypos, uint8_t *status);


VISCA_API uint32_t
VISCA_set_register(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t reg_num, uint8_t reg_val);

VISCA_API uint32_t
VISCA_get_register(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t reg_num, uint8_t* reg_val);


VISCA_API uint32_t
VISCA_get_temperature(VISCAInterface_t *iface, VISCACamera_t *camera, int8_t *temp);

VISCA_API uint32_t
VISCA_get_contrast(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);

VISCA_API uint32_t
VISCA_set_on_defog_level(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t value);

VISCA_API uint32_t
VISCA_set_off_defog(VISCAInterface_t *iface, VISCACamera_t *camera);

VISCA_API uint32_t
VISCA_set_nr(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t value);

VISCA_API uint32_t
VISCA_set_23dnr(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t value);

VISCA_API uint32_t
VISCA_get_spot_awb_display_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);

/* Power */
VISCA_API uint32_t VISCA_set_power_on(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_power_off(VISCAInterface_t *iface, VISCACamera_t *camera);

/* Cancel */
VISCA_API uint32_t VISCA_cancel_command(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t socket);

/* Lens Initialize */
VISCA_API uint32_t VISCA_set_lens_initialize(VISCAInterface_t *iface, VISCACamera_t *camera);

/* Camera Reset */
VISCA_API uint32_t VISCA_set_camera_reset(VISCAInterface_t *iface, VISCACamera_t *camera);

/* VE / WDR */
VISCA_API uint32_t VISCA_set_ve_on(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_ve_off(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_wd_on(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_ve_params(VISCAInterface_t *iface, VISCACamera_t *camera,
                                       uint8_t brightness, uint8_t compensation, uint8_t level);

/* AE Response */
VISCA_API uint32_t VISCA_set_ae_response_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t value);
VISCA_API uint32_t VISCA_get_ae_response_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);

/* Gain Limit */
VISCA_API uint32_t VISCA_set_gain_limit(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t value);

/* Backlight */
VISCA_API uint32_t VISCA_set_backlight_on(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_backlight_off(VISCAInterface_t *iface, VISCACamera_t *camera);

/* Spot AE */
VISCA_API uint32_t VISCA_set_spot_ae_param(VISCAInterface_t *iface, VISCACamera_t *camera,
                                           uint8_t x1, uint8_t y1, uint8_t x2, uint8_t y2);

/* Stabilizer Level (special category 0x7E) */
VISCA_API uint32_t VISCA_set_stabilizer_level(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t level);

/* Mute Toggle */
VISCA_API uint32_t VISCA_set_mute_toggle(VISCAInterface_t *iface, VISCACamera_t *camera);

/* Continuous Focus Position Reply */
VISCA_API uint32_t VISCA_set_cont_focus_pos_reply_on(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_cont_focus_pos_reply_off(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_cont_focus_pos_interval(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t interval);
VISCA_API uint32_t VISCA_get_cont_focus_pos_reply_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);
VISCA_API uint32_t VISCA_get_cont_focus_pos_interval(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *interval);

/* AF Full Scan One Push */
VISCA_API uint32_t VISCA_set_focus_full_scan_one_push(VISCAInterface_t *iface, VISCACamera_t *camera);

/* Zoom Direct with Focus (ZoomFocus) — уже есть но исправим сигнатуру */

/* Block Inquiry */
VISCA_API uint32_t VISCA_inquiry_block_lens_ctrl(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_inquiry_block_cam_ctrl(VISCAInterface_t *iface, VISCACamera_t *camera);

/* Iris / Shutter / Gain Inquiry (category 0x04) */
VISCA_API uint32_t VISCA_get_iris_pos(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *value);
VISCA_API uint32_t VISCA_get_shutter_pos(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *value);
VISCA_API uint32_t VISCA_get_gain_pos(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *value);

/* D-Zoom Direct */
VISCA_API uint32_t VISCA_set_dzoom_direct(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t position);

/* Spot AE Inquiry */
VISCA_API uint32_t VISCA_get_spot_ae_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);
VISCA_API uint32_t VISCA_get_spot_ae_param(VISCAInterface_t *iface, VISCACamera_t *camera,
                                           uint8_t *x1, uint8_t *y1, uint8_t *x2, uint8_t *y2);

/* VE Inquiry */
VISCA_API uint32_t VISCA_get_ve_params(VISCAInterface_t *iface, VISCACamera_t *camera,
                                       uint8_t *brightness, uint8_t *compensation, uint8_t *level);

/* Flicker Detection (category 0x05) */
VISCA_API uint32_t VISCA_get_flicker_detection(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);

/* HLC Inquiry */
VISCA_API uint32_t VISCA_get_hlc_parameters(VISCAInterface_t *iface, VISCACamera_t *camera,
                                            uint8_t *level, uint8_t *mask);

/* Min Shutter Inquiry */
VISCA_API uint32_t VISCA_get_min_shutter_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);

/* ICR Inquiry */
VISCA_API uint32_t VISCA_get_icr_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);
VISCA_API uint32_t VISCA_get_auto_icr_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);

/* Focus Mode Inquiry: 8x 09 04 38 FF -> y0 50 02 (Auto) / 03 (Manual) */
VISCA_API uint32_t VISCA_get_focus_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *mode);

/* AF Movement Mode (CAM_AFMode, 8x 01 04 57 pp FF) и его запрос */
VISCA_API uint32_t VISCA_set_normal_af_mode(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_interval_af_mode(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_zoom_trig_af_mode(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_active_interval_af_mode(VISCAInterface_t *iface, VISCACamera_t *camera,
                                                     uint16_t move_time, uint16_t interval);
VISCA_API uint32_t VISCA_get_af_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *mode);

/* ══════════════════════════════════════════════════════════════════════
 *  EV9500M: команды, описанные в протоколе ГОЭН-220 (табл. 6),
 *  но отсутствовавшие в заголовке libvisca.
 * ══════════════════════════════════════════════════════════════════════ */
/* Управление экспозицией / изображением */
VISCA_API uint32_t VISCA_set_flicker_reduction_on(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_flicker_reduction_off(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_gamma(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t mode);
VISCA_API uint32_t VISCA_set_gamma_offset_value(VISCAInterface_t *iface, VISCACamera_t *camera, int8_t gamma_offset);
VISCA_API uint32_t VISCA_set_stabilizer(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t mode);
VISCA_API uint32_t VISCA_set_auto_icr(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t mode);
VISCA_API uint32_t VISCA_set_auto_icr_threshold(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t value);
VISCA_API uint32_t VISCA_set_picture_flip(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t on_off);
VISCA_API uint32_t VISCA_set_hlc(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t level, uint8_t mask);
VISCA_API uint32_t VISCA_set_wb_sodium_outdoor_auto(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_spot_ae_display(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t on_off);
VISCA_API uint32_t VISCA_set_spot_awb_display(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t on_off);

/* Расширенная компенсация экспозиции (8x 01 04 1F ...) */
VISCA_API uint32_t VISCA_set_ex_exp_comp_up(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t step);
VISCA_API uint32_t VISCA_set_ex_exp_comp_down(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t step);
VISCA_API uint32_t VISCA_set_ex_exp_comp_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t value);
VISCA_API uint32_t VISCA_set_spot_awb_on(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_spot_awb_off(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_get_spot_awb_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);
VISCA_API uint32_t VISCA_set_spot_awb_position(VISCAInterface_t *iface, VISCACamera_t *camera,
                                                uint8_t x1, uint8_t y1, uint8_t x2, uint8_t y2);
VISCA_API uint32_t VISCA_get_spot_awb_display_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);
VISCA_API uint32_t VISCA_set_on_highsens(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_off_highsens(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_on_min_shutter(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_off_min_shutter(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_shutter_limit(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t value);
VISCA_API uint32_t VISCA_get_shutter_limit(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);

/* Spot Focus / IR-коррекция / Freeze (реализованы в libvisca.cpp, но не были объявлены) */
VISCA_API uint32_t VISCA_set_on_spot_focus(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_off_spot_focus(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_get_spot_focus(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);
VISCA_API uint32_t VISCA_set_spot_focus_param(VISCAInterface_t *iface, VISCACamera_t *camera,
                                               uint8_t x1, uint8_t y1, uint8_t x2, uint8_t y2);
VISCA_API uint32_t VISCA_get_spot_focus_param(VISCAInterface_t *iface, VISCACamera_t *camera,
                                               uint8_t *x1, uint8_t *y1, uint8_t *x2, uint8_t *y2);
VISCA_API uint32_t VISCA_set_on_spot_focus_display(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_off_spot_focus_display(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_get_spot_focus_display(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);
VISCA_API uint32_t VISCA_set_standard_ir_correction(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_light_ir_correction(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_get_ir_correction(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);
VISCA_API uint32_t VISCA_set_freeze_on(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_freeze_off(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_get_freeze_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);

/* Недостающие inquiry объектива */
VISCA_API uint32_t VISCA_get_af_time_setting(VISCAInterface_t *iface, VISCACamera_t *camera,
                                              uint16_t *move_time, uint16_t *interval);
VISCA_API uint32_t VISCA_get_dzoom_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *mode);
VISCA_API uint32_t VISCA_get_dzoom_pos(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *pos);
VISCA_API uint32_t VISCA_get_cont_zoom_pos_reply_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);
VISCA_API uint32_t VISCA_get_cont_zoom_pos_interval(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *interval);

/* NR Inquiry */
VISCA_API uint32_t VISCA_get_nr_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *value);
// CAM_NR2D3Dinq: 8x 09 05 53 FF → y0 50 0p 0q FF
VISCA_API uint32_t VISCA_get_nr_2d3d_value(VISCAInterface_t *iface, VISCACamera_t *camera,
                                           uint8_t *dnr2, uint8_t *dnr3);

/* ══════════════════════════════════════════════════════════════════════
 *  Экспорт функций, реализованных в libvisca.cpp, но отсутствовавших
 *  в заголовке (команды Command List FCB-EV9500M, стр. 37-42).
 * ══════════════════════════════════════════════════════════════════════ */
/* Auto ICR / Alarm */
VISCA_API uint32_t VISCA_get_auto_icr_alarm(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);
VISCA_API uint32_t VISCA_get_auto_icr_threshold(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *value);
VISCA_API uint32_t VISCA_set_on_auto_zero_lux(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_on_color_auto_zero_lux(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_off_auto_zero_lux(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_auto_zero_lux_treshold(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t treshold);
VISCA_API uint32_t VISCA_set_on_auto_zero_lux_alarm_reply(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_off_auto_zero_lux_alarm_reply(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_ex_auto_zero_lux_threshold_on_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t th);
VISCA_API uint32_t VISCA_set_ex_auto_zero_lux_threshold_off_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t th);

/* Цвет: Chroma Suppress / Color Gain / Color Hue / Contrast */
VISCA_API uint32_t VISCA_get_chroma_suppress(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);
VISCA_API uint32_t VISCA_set_chroma_suppress(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t chroma);
VISCA_API uint32_t VISCA_get_color_gain_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);
VISCA_API uint32_t VISCA_set_color_gain_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t color_gain);
VISCA_API uint32_t VISCA_set_ex_color_gain_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t gain);
VISCA_API uint32_t VISCA_get_color_hue_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);
VISCA_API uint32_t VISCA_set_color_hue_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t color_hue);
VISCA_API uint32_t VISCA_set_ex_color_hue_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t hue);
VISCA_API uint32_t VISCA_set_contr_adj_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t value);

/* Picture Flip / Mute / Display */
VISCA_API uint32_t VISCA_get_flip_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);
VISCA_API uint32_t VISCA_set_flip_on(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_flip_off(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_get_mute_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);
VISCA_API uint32_t VISCA_set_mute_on(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_mute_off(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_mute_onoff(VISCAInterface_t *iface, VISCACamera_t *camera);

/* Wide-D / VE */
VISCA_API uint32_t VISCA_get_wd_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);
VISCA_API uint32_t VISCA_get_wd_parameters(VISCAInterface_t *iface, VISCACamera_t *camera,
                                           uint8_t *brightness, uint8_t *br_compensation_sel,
                                           uint8_t *compensation_lvl);
VISCA_API uint32_t VISCA_set_wd_off(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_wd_on_cam1(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_wd_parameters(VISCAInterface_t *iface, VISCACamera_t *camera,
                                           uint8_t brightness, uint8_t br_compensation_sel,
                                           uint8_t compensation_lvl);

/* HLC / Flicker / WB / Gamma Offset / Spot AWB */
VISCA_API uint32_t VISCA_set_hlc_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t hlc_level, uint8_t mask_level);
VISCA_API uint32_t VISCA_set_flicker_reduction_on_simple(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_flicker_reduction_off_simple(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_wb_outdoor_auto(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_wb_sodium_auto(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_wb_sodium_fixed(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_get_gamma_offset_value(VISCAInterface_t *iface, VISCACamera_t *camera, int16_t *value);
VISCA_API uint32_t VISCA_get_spot_awb_parameter(VISCAInterface_t *iface, VISCACamera_t *camera,
                                                 uint8_t *x1, uint8_t *y1, uint8_t *x2, uint8_t *y2);
VISCA_API uint32_t VISCA_set_spot_awb_display_on(VISCAInterface_t *iface, VISCACamera_t *camera);

/* Motion Detection / Continuous Position Reply / Privacy Zone / Stabilizer (legacy) */
VISCA_API uint32_t VISCA_get_md_mode_cam(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);
VISCA_API uint32_t VISCA_set_md_on(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_md_off(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_md_function(VISCAInterface_t *iface, VISCACamera_t *camera,
                                         uint8_t mode, uint8_t sensitivity,
                                         uint8_t detect_area_x1, uint8_t detect_area_y1,
                                         uint8_t detect_area_x2, uint8_t detect_area_y2);
VISCA_API uint32_t VISCA_get_continous_zoompos_reply_mode(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t *value);
VISCA_API uint32_t VISCA_get_continous_zoompos_reply_interval(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t *v_interval);
VISCA_API uint32_t VISCA_set_continous_zoompos_reply_on(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_continous_zoompos_reply_off(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_continous_zoompos_reply_interval(VISCAInterface_t *iface, VISCACamera_t *camera, uint16_t v_interval);
VISCA_API uint32_t VISCA_set_privacy_zone_mask(VISCAInterface_t *iface, VISCACamera_t *camera,
                                               uint8_t zone_id, uint8_t modify,
                                               uint8_t width, uint8_t height);
VISCA_API uint32_t VISCA_set_privacy_zone_display(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t mask);
VISCA_API uint32_t VISCA_set_privacy_zone_color(VISCAInterface_t *iface, VISCACamera_t *camera,
                                                uint32_t color, uint8_t brightness, uint8_t saturation);
VISCA_API uint32_t VISCA_set_cam_stabilizer(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t power);
VISCA_API uint32_t VISCA_set_center_line_on(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_center_line_off(VISCAInterface_t *iface, VISCACamera_t *camera);

// Устаревшее имя: на самом деле читает SpotFocus Parameter (01 05 69 00).
// Предпочтительно VISCA_get_spot_focus_param().
VISCA_API uint32_t VISCA_get_active_interval_af_mode(VISCAInterface_t *iface, VISCACamera_t *camera,
                                                     uint8_t *x1, uint8_t *y1, uint8_t *x2, uint8_t *y2);

/* Extended Exposure */
VISCA_API uint32_t VISCA_set_ex_exp_comp_reset(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_ex_aperture_reset(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_ex_aperture_up(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t step);
VISCA_API uint32_t VISCA_set_ex_aperture_down(VISCAInterface_t *iface, VISCACamera_t *camera, uint8_t step);
VISCA_API uint32_t VISCA_set_ex_aperture_value(VISCAInterface_t *iface, VISCACamera_t *camera, uint32_t value);

/* Команды Command List, добавленные по даташиту FCB-EV9500M */
VISCA_API uint32_t VISCA_set_mem_save(VISCAInterface_t *iface, VISCACamera_t *camera,
                                      uint8_t addr, uint16_t data);
VISCA_API uint32_t VISCA_set_privacy_zone_pan_tilt_angle(VISCAInterface_t *iface, VISCACamera_t *camera,
                                                         uint16_t pan, uint16_t tilt);
VISCA_API uint32_t VISCA_set_privacy_zone_ptz_mask(VISCAInterface_t *iface, VISCACamera_t *camera,
                                                   uint8_t zone, uint16_t pan, uint16_t tilt, uint16_t zoom);
VISCA_API uint32_t VISCA_set_non_interlock_mask(VISCAInterface_t *iface, VISCACamera_t *camera,
                                                uint8_t zone, uint8_t x, uint8_t y, uint8_t w, uint8_t h);
VISCA_API uint32_t VISCA_set_md_window(VISCAInterface_t *iface, VISCACamera_t *camera,
                                       uint8_t frame, uint8_t x, uint8_t y, uint8_t stop_h, uint8_t stop_v);
VISCA_API uint32_t VISCA_set_display_switch(VISCAInterface_t *iface, VISCACamera_t *camera);
VISCA_API uint32_t VISCA_set_multiline_title_set1(VISCAInterface_t *iface, VISCACamera_t *camera,
                                                  uint8_t line, uint8_t hpos, uint8_t color, uint8_t blink);
VISCA_API uint32_t VISCA_set_multiline_title_set2_3(VISCAInterface_t *iface, VISCACamera_t *camera,
                                                    uint8_t set_num, uint8_t line,
                                                    const uint8_t chars[10]);

/* Utility */
VISCA_API uint32_t
VISCA_usleep(uint32_t useconds);

#ifdef __cplusplus
} /* closing brace for extern "C" */
#endif

#endif /* __LIBVISCA_H__ */

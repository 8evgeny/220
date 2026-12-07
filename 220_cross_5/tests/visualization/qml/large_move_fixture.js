/* Generated from GoenSim.run() by /tmp/opencode/gen_large_move.js — DO NOT EDIT BY HAND.
 * ДАННЫЕ ИЗ МОДЕЛИ GoenSim (host/QEMU), НЕ ДАННЫЕ ПЛАТЫ.
 * Ось X = pitch (угол места), ось Z = yaw (азимут). */
var LARGE_MOVE_FIXTURE = {
  "schema": 1,
  "generator": "GoenSim.run() from Software/tests/visualization/sim_core.js",
  "disclaimer": "ДАННЫЕ ИЗ МОДЕЛИ GoenSim (host/QEMU), НЕ ДАННЫЕ ПЛАТЫ",
  "axisConvention": "X = pitch (угол места), Z = yaw (азимут)",
  "dtMs": 20,
  "scenarioCount": 10,
  "scenarios": [
    {
      "id": "d30_diag_current",
      "name": "30° диагональ · текущий ff",
      "cfg": {
        "stepDeg": 30,
        "diagonal": true,
        "controlLaw": "ff",
        "durationMs": 6000
      },
      "notes": "Текущий закон (production-совместимый ff), калиброванные константы.",
      "metrics": {
        "overshootX": 6.28854,
        "overshootZ": 6.2805,
        "finalErrX": -0.00059,
        "finalErrZ": -0.00059,
        "cmdFlip": 3,
        "TV": 163.44152,
        "maxDeviationFromLine": 0.106596,
        "deviationAtMs": 200,
        "numberOfZSignChanges": 2,
        "settleMs": 3820,
        "T_phys": 1331
      },
      "theory": {
        "T_min": 1331,
        "T_move": 1150,
        "deadTimeMs": 181,
        "regime": "trapezoid",
        "a_eff": 200,
        "platform": "rk3588_mali"
      },
      "samples": [
        {
          "t": 0,
          "expected_yaw": 0,
          "expected_pitch": 0,
          "real_yaw": -0.01273,
          "real_pitch": 0.006030000000000001,
          "cmd_yaw": 0.627131,
          "cmd_pitch": -0.307684
        },
        {
          "t": 20,
          "expected_yaw": 0.04,
          "expected_pitch": 0.04,
          "real_yaw": -0.02479,
          "real_pitch": 0.012060000000000001,
          "cmd_yaw": 1.0489709999999999,
          "cmd_pitch": -0.03592400000000001
        },
        {
          "t": 40,
          "expected_yaw": 0.16,
          "expected_pitch": 0.16,
          "real_yaw": -0.03752,
          "real_pitch": 0.01876,
          "cmd_yaw": 1.648971,
          "cmd_pitch": 0.564076
        },
        {
          "t": 60,
          "expected_yaw": 0.36,
          "expected_pitch": 0.36,
          "real_yaw": -0.05025,
          "real_pitch": 0.02479,
          "cmd_yaw": 2.248971,
          "cmd_pitch": 1.1640759999999999
        },
        {
          "t": 80,
          "expected_yaw": 0.64,
          "expected_pitch": 0.64,
          "real_yaw": -0.06298000000000001,
          "real_pitch": 0.03082,
          "cmd_yaw": 2.848971,
          "cmd_pitch": 1.7640759999999998
        },
        {
          "t": 100,
          "expected_yaw": 1,
          "expected_pitch": 1,
          "real_yaw": -0.07437,
          "real_pitch": 0.03685,
          "cmd_yaw": 3.4489710000000002,
          "cmd_pitch": 2.364076
        },
        {
          "t": 120,
          "expected_yaw": 1.44,
          "expected_pitch": 1.44,
          "real_yaw": -0.08509,
          "real_pitch": 0.042210000000000004,
          "cmd_yaw": 4.048971000000001,
          "cmd_pitch": 2.964076
        },
        {
          "t": 140,
          "expected_yaw": 1.9600000000000004,
          "expected_pitch": 1.9600000000000004,
          "real_yaw": -0.09179,
          "real_pitch": 0.04757,
          "cmd_yaw": 4.648971,
          "cmd_pitch": 3.564076
        },
        {
          "t": 160,
          "expected_yaw": 2.5500000000000003,
          "expected_pitch": 2.5500000000000003,
          "real_yaw": -0.09246,
          "real_pitch": 0.05494,
          "cmd_yaw": 5.248971,
          "cmd_pitch": 4.164076
        },
        {
          "t": 180,
          "expected_yaw": 3.15,
          "expected_pitch": 3.15,
          "real_yaw": -0.08509,
          "real_pitch": 0.06566,
          "cmd_yaw": 5.848971,
          "cmd_pitch": 4.764075999999999
        },
        {
          "t": 200,
          "expected_yaw": 3.7500000000000004,
          "expected_pitch": 3.7500000000000004,
          "real_yaw": -0.06767000000000001,
          "real_pitch": 0.08308,
          "cmd_yaw": 6.448970999999999,
          "cmd_pitch": 5.364075999999999
        },
        {
          "t": 220,
          "expected_yaw": 4.35,
          "expected_pitch": 4.35,
          "real_yaw": -0.03953,
          "real_pitch": 0.10921,
          "cmd_yaw": 7.048970999999999,
          "cmd_pitch": 5.964075999999999
        },
        {
          "t": 240,
          "expected_yaw": 4.949999999999999,
          "expected_pitch": 4.949999999999999,
          "real_yaw": 0.00134,
          "real_pitch": 0.14606,
          "cmd_yaw": 7.648970999999999,
          "cmd_pitch": 6.564075999999998
        },
        {
          "t": 260,
          "expected_yaw": 5.550000000000001,
          "expected_pitch": 5.550000000000001,
          "real_yaw": 0.05427,
          "real_pitch": 0.19497,
          "cmd_yaw": 8.248970999999997,
          "cmd_pitch": 7.164075999999998
        },
        {
          "t": 280,
          "expected_yaw": 6.15,
          "expected_pitch": 6.15,
          "real_yaw": 0.11993000000000001,
          "real_pitch": 0.25661,
          "cmd_yaw": 8.848970999999999,
          "cmd_pitch": 7.7640759999999975
        },
        {
          "t": 300,
          "expected_yaw": 6.75,
          "expected_pitch": 6.75,
          "real_yaw": 0.19832,
          "real_pitch": 0.33098,
          "cmd_yaw": 9.448970999999998,
          "cmd_pitch": 8.364075999999997
        },
        {
          "t": 320,
          "expected_yaw": 7.3500000000000005,
          "expected_pitch": 7.3500000000000005,
          "real_yaw": 0.28743,
          "real_pitch": 0.41808,
          "cmd_yaw": 10.048970999999998,
          "cmd_pitch": 8.964075999999997
        },
        {
          "t": 340,
          "expected_yaw": 7.950000000000001,
          "expected_pitch": 7.950000000000001,
          "real_yaw": 0.3886,
          "real_pitch": 0.51724,
          "cmd_yaw": 10.648970999999998,
          "cmd_pitch": 9.564075999999996
        },
        {
          "t": 360,
          "expected_yaw": 8.55,
          "expected_pitch": 8.55,
          "real_yaw": 0.50116,
          "real_pitch": 0.6277900000000001,
          "cmd_yaw": 11.248970999999997,
          "cmd_pitch": 10.164075999999996
        },
        {
          "t": 380,
          "expected_yaw": 9.15,
          "expected_pitch": 9.15,
          "real_yaw": 0.62511,
          "real_pitch": 0.74973,
          "cmd_yaw": 11.848970999999997,
          "cmd_pitch": 10.764075999999996
        },
        {
          "t": 400,
          "expected_yaw": 9.75,
          "expected_pitch": 9.75,
          "real_yaw": 0.7604500000000001,
          "real_pitch": 0.8830600000000001,
          "cmd_yaw": 12.448970999999997,
          "cmd_pitch": 11.364075999999995
        },
        {
          "t": 420,
          "expected_yaw": 10.350000000000001,
          "expected_pitch": 10.350000000000001,
          "real_yaw": 0.90718,
          "real_pitch": 1.0277800000000001,
          "cmd_yaw": 13.048970999999996,
          "cmd_pitch": 11.964075999999995
        },
        {
          "t": 440,
          "expected_yaw": 10.950000000000001,
          "expected_pitch": 10.950000000000001,
          "real_yaw": 1.06597,
          "real_pitch": 1.18389,
          "cmd_yaw": 13.648970999999996,
          "cmd_pitch": 12.564075999999995
        },
        {
          "t": 460,
          "expected_yaw": 11.55,
          "expected_pitch": 11.55,
          "real_yaw": 1.23682,
          "real_pitch": 1.35139,
          "cmd_yaw": 14.248970999999996,
          "cmd_pitch": 13.164075999999994
        },
        {
          "t": 480,
          "expected_yaw": 12.149999999999999,
          "expected_pitch": 12.149999999999999,
          "real_yaw": 1.41906,
          "real_pitch": 1.53095,
          "cmd_yaw": 14.848970999999995,
          "cmd_pitch": 13.764075999999994
        },
        {
          "t": 500,
          "expected_yaw": 12.75,
          "expected_pitch": 12.75,
          "real_yaw": 1.6147,
          "real_pitch": 1.7225700000000002,
          "cmd_yaw": 15.448970999999995,
          "cmd_pitch": 14.364075999999994
        },
        {
          "t": 520,
          "expected_yaw": 13.35,
          "expected_pitch": 13.35,
          "real_yaw": 1.82173,
          "real_pitch": 1.92692,
          "cmd_yaw": 16.048970999999995,
          "cmd_pitch": 14.964075999999993
        },
        {
          "t": 540,
          "expected_yaw": 13.950000000000001,
          "expected_pitch": 13.950000000000001,
          "real_yaw": 2.04082,
          "real_pitch": 2.1426600000000002,
          "cmd_yaw": 16.648970999999992,
          "cmd_pitch": 15.564075999999993
        },
        {
          "t": 560,
          "expected_yaw": 14.55,
          "expected_pitch": 14.55,
          "real_yaw": 2.27197,
          "real_pitch": 2.37113,
          "cmd_yaw": 17.248970999999994,
          "cmd_pitch": 16.164075999999994
        },
        {
          "t": 580,
          "expected_yaw": 15.149999999999999,
          "expected_pitch": 15.149999999999999,
          "real_yaw": 2.51518,
          "real_pitch": 2.61099,
          "cmd_yaw": 17.848970999999995,
          "cmd_pitch": 16.764075999999996
        },
        {
          "t": 600,
          "expected_yaw": 15.749999999999998,
          "expected_pitch": 15.749999999999998,
          "real_yaw": 2.7704500000000003,
          "real_pitch": 2.8635800000000002,
          "cmd_yaw": 18.448970999999997,
          "cmd_pitch": 17.364075999999997
        },
        {
          "t": 620,
          "expected_yaw": 16.35,
          "expected_pitch": 16.35,
          "real_yaw": 3.03778,
          "real_pitch": 3.12756,
          "cmd_yaw": 19.048970999999998,
          "cmd_pitch": 17.964076
        },
        {
          "t": 640,
          "expected_yaw": 16.95,
          "expected_pitch": 16.95,
          "real_yaw": 3.3165,
          "real_pitch": 3.40427,
          "cmd_yaw": 19.648971,
          "cmd_pitch": 18.564076
        },
        {
          "t": 660,
          "expected_yaw": 17.55,
          "expected_pitch": 17.55,
          "real_yaw": 3.60795,
          "real_pitch": 3.69237,
          "cmd_yaw": 20.248971,
          "cmd_pitch": 19.164076
        },
        {
          "t": 680,
          "expected_yaw": 18.15,
          "expected_pitch": 18.15,
          "real_yaw": 3.91079,
          "real_pitch": 3.99186,
          "cmd_yaw": 20.848971000000002,
          "cmd_pitch": 19.764076000000003
        },
        {
          "t": 700,
          "expected_yaw": 18.749999999999996,
          "expected_pitch": 18.749999999999996,
          "real_yaw": 4.22569,
          "real_pitch": 4.30408,
          "cmd_yaw": 21.448971000000004,
          "cmd_pitch": 20.364076000000004
        },
        {
          "t": 720,
          "expected_yaw": 19.349999999999998,
          "expected_pitch": 19.349999999999998,
          "real_yaw": 4.55265,
          "real_pitch": 4.62836,
          "cmd_yaw": 22.048971000000005,
          "cmd_pitch": 20.964076000000006
        },
        {
          "t": 740,
          "expected_yaw": 19.95,
          "expected_pitch": 19.95,
          "real_yaw": 4.89167,
          "real_pitch": 4.96403,
          "cmd_yaw": 22.648971000000007,
          "cmd_pitch": 21.564076000000007
        },
        {
          "t": 760,
          "expected_yaw": 20.55,
          "expected_pitch": 20.55,
          "real_yaw": 5.24275,
          "real_pitch": 5.31243,
          "cmd_yaw": 23.248971000000008,
          "cmd_pitch": 22.16407600000001
        },
        {
          "t": 780,
          "expected_yaw": 21.15,
          "expected_pitch": 21.15,
          "real_yaw": 5.6058900000000005,
          "real_pitch": 5.67222,
          "cmd_yaw": 23.84897100000001,
          "cmd_pitch": 22.76407600000001
        },
        {
          "t": 800,
          "expected_yaw": 21.75,
          "expected_pitch": 21.75,
          "real_yaw": 5.98109,
          "real_pitch": 6.0440700000000005,
          "cmd_yaw": 24.44897100000001,
          "cmd_pitch": 23.36407600000001
        },
        {
          "t": 820,
          "expected_yaw": 22.349999999999998,
          "expected_pitch": 22.349999999999998,
          "real_yaw": 6.36835,
          "real_pitch": 6.42798,
          "cmd_yaw": 25.048971000000012,
          "cmd_pitch": 23.964076000000013
        },
        {
          "t": 840,
          "expected_yaw": 22.95,
          "expected_pitch": 22.95,
          "real_yaw": 6.767,
          "real_pitch": 6.82462,
          "cmd_yaw": 25.648971000000014,
          "cmd_pitch": 24.564076000000014
        },
        {
          "t": 860,
          "expected_yaw": 23.549999999999997,
          "expected_pitch": 23.549999999999997,
          "real_yaw": 7.178380000000001,
          "real_pitch": 7.2326500000000005,
          "cmd_yaw": 26.248971000000015,
          "cmd_pitch": 25.164076000000016
        },
        {
          "t": 880,
          "expected_yaw": 24.15,
          "expected_pitch": 24.15,
          "real_yaw": 7.6011500000000005,
          "real_pitch": 7.6527400000000005,
          "cmd_yaw": 26.848971000000017,
          "cmd_pitch": 25.764076000000017
        },
        {
          "t": 900,
          "expected_yaw": 24.75,
          "expected_pitch": 24.75,
          "real_yaw": 8.03665,
          "real_pitch": 8.08489,
          "cmd_yaw": 27.448971000000018,
          "cmd_pitch": 26.36407600000002
        },
        {
          "t": 920,
          "expected_yaw": 25.35,
          "expected_pitch": 25.35,
          "real_yaw": 8.48354,
          "real_pitch": 8.52843,
          "cmd_yaw": 28.04897100000002,
          "cmd_pitch": 26.96407600000002
        },
        {
          "t": 940,
          "expected_yaw": 25.95,
          "expected_pitch": 25.95,
          "real_yaw": 8.942490000000001,
          "real_pitch": 8.9847,
          "cmd_yaw": 28.64897100000002,
          "cmd_pitch": 27.56407600000002
        },
        {
          "t": 960,
          "expected_yaw": 26.549999999999997,
          "expected_pitch": 26.549999999999997,
          "real_yaw": 9.4135,
          "real_pitch": 9.45303,
          "cmd_yaw": 29.248971000000022,
          "cmd_pitch": 28.164076000000023
        },
        {
          "t": 980,
          "expected_yaw": 27.15,
          "expected_pitch": 27.15,
          "real_yaw": 9.89657,
          "real_pitch": 9.93275,
          "cmd_yaw": 29.848971000000024,
          "cmd_pitch": 28.764076000000024
        },
        {
          "t": 1000,
          "expected_yaw": 27.750000000000004,
          "expected_pitch": 27.750000000000004,
          "real_yaw": 10.3917,
          "real_pitch": 10.4252,
          "cmd_yaw": 30.448971000000025,
          "cmd_pitch": 29.364076000000026
        },
        {
          "t": 1020,
          "expected_yaw": 28.310000000000002,
          "expected_pitch": 28.310000000000002,
          "real_yaw": 10.89889,
          "real_pitch": 10.92904,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1040,
          "expected_yaw": 28.790000000000003,
          "expected_pitch": 28.790000000000003,
          "real_yaw": 11.41747,
          "real_pitch": 11.44494,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1060,
          "expected_yaw": 29.19,
          "expected_pitch": 29.19,
          "real_yaw": 11.948780000000001,
          "real_pitch": 11.972900000000001,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1080,
          "expected_yaw": 29.51,
          "expected_pitch": 29.51,
          "real_yaw": 12.49215,
          "real_pitch": 12.512920000000001,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1100,
          "expected_yaw": 29.75,
          "expected_pitch": 29.75,
          "real_yaw": 13.04691,
          "real_pitch": 13.065000000000001,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1120,
          "expected_yaw": 29.91,
          "expected_pitch": 29.91,
          "real_yaw": 13.61373,
          "real_pitch": 13.62914,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1140,
          "expected_yaw": 29.99,
          "expected_pitch": 29.99,
          "real_yaw": 14.1906,
          "real_pitch": 14.204,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1160,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 14.776850000000001,
          "real_pitch": 14.78757,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1180,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 15.36913,
          "real_pitch": 15.37851,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1200,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 15.965430000000001,
          "real_pitch": 15.97414,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1220,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 16.56374,
          "real_pitch": 16.57178,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1240,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 17.16272,
          "real_pitch": 17.17076,
          "cmd_yaw": 30.027130999999997,
          "cmd_pitch": 29.092316
        },
        {
          "t": 1260,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 17.76103,
          "real_pitch": 17.769740000000002,
          "cmd_yaw": 29.427130999999996,
          "cmd_pitch": 28.492316
        },
        {
          "t": 1280,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 18.35934,
          "real_pitch": 18.36738,
          "cmd_yaw": 28.827130999999994,
          "cmd_pitch": 27.892315999999997
        },
        {
          "t": 1300,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 18.956310000000002,
          "real_pitch": 18.96502,
          "cmd_yaw": 28.227130999999993,
          "cmd_pitch": 27.292315999999996
        },
        {
          "t": 1320,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 19.55395,
          "real_pitch": 19.56199,
          "cmd_yaw": 27.62713099999999,
          "cmd_pitch": 26.692315999999995
        },
        {
          "t": 1340,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 20.15025,
          "real_pitch": 20.15896,
          "cmd_yaw": 27.02713099999999,
          "cmd_pitch": 26.092315999999993
        },
        {
          "t": 1360,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 20.74588,
          "real_pitch": 20.75459,
          "cmd_yaw": 26.42713099999999,
          "cmd_pitch": 25.49231599999999
        },
        {
          "t": 1380,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 21.338160000000002,
          "real_pitch": 21.3462,
          "cmd_yaw": 25.827130999999987,
          "cmd_pitch": 24.89231599999999
        },
        {
          "t": 1400,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 21.92508,
          "real_pitch": 21.933120000000002,
          "cmd_yaw": 25.227130999999986,
          "cmd_pitch": 24.29231599999999
        },
        {
          "t": 1420,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 22.50329,
          "real_pitch": 22.51133,
          "cmd_yaw": 24.627130999999984,
          "cmd_pitch": 23.692315999999987
        },
        {
          "t": 1440,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 23.07212,
          "real_pitch": 23.07949,
          "cmd_yaw": 24.027130999999983,
          "cmd_pitch": 23.092315999999986
        },
        {
          "t": 1460,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 23.628890000000002,
          "real_pitch": 23.63626,
          "cmd_yaw": 23.42713099999998,
          "cmd_pitch": 22.492315999999985
        },
        {
          "t": 1480,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 24.17293,
          "real_pitch": 24.180300000000003,
          "cmd_yaw": 22.82713099999998,
          "cmd_pitch": 21.892315999999983
        },
        {
          "t": 1500,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 24.704240000000002,
          "real_pitch": 24.71161,
          "cmd_yaw": 22.22713099999998,
          "cmd_pitch": 21.292315999999982
        },
        {
          "t": 1520,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 25.222820000000002,
          "real_pitch": 25.23086,
          "cmd_yaw": 21.627130999999977,
          "cmd_pitch": 20.69231599999998
        },
        {
          "t": 1540,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 25.72934,
          "real_pitch": 25.736710000000002,
          "cmd_yaw": 21.027130999999976,
          "cmd_pitch": 20.09231599999998
        },
        {
          "t": 1560,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 26.2238,
          "real_pitch": 26.231840000000002,
          "cmd_yaw": 20.427130999999974,
          "cmd_pitch": 19.492315999999978
        },
        {
          "t": 1580,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 26.706870000000002,
          "real_pitch": 26.71491,
          "cmd_yaw": 19.827130999999973,
          "cmd_pitch": 18.892315999999976
        },
        {
          "t": 1600,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 27.17922,
          "real_pitch": 27.186590000000002,
          "cmd_yaw": 19.22713099999997,
          "cmd_pitch": 18.292315999999975
        },
        {
          "t": 1620,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 27.63951,
          "real_pitch": 27.647550000000003,
          "cmd_yaw": 18.62713099999997,
          "cmd_pitch": 17.692315999999973
        },
        {
          "t": 1640,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 28.089080000000003,
          "real_pitch": 28.09645,
          "cmd_yaw": 18.02713099999997,
          "cmd_pitch": 17.092315999999972
        },
        {
          "t": 1660,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 28.526590000000002,
          "real_pitch": 28.53463,
          "cmd_yaw": 17.427130999999967,
          "cmd_pitch": 16.49231599999997
        },
        {
          "t": 1680,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 28.95204,
          "real_pitch": 28.96008,
          "cmd_yaw": 16.827130999999966,
          "cmd_pitch": 15.892315999999967
        },
        {
          "t": 1700,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.3661,
          "real_pitch": 29.37414,
          "cmd_yaw": 16.227130999999968,
          "cmd_pitch": 15.292315999999968
        },
        {
          "t": 1720,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.7681,
          "real_pitch": 29.775470000000002,
          "cmd_yaw": 15.627130999999968,
          "cmd_pitch": 14.692315999999968
        },
        {
          "t": 1740,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.15737,
          "real_pitch": 30.16541,
          "cmd_yaw": 15.027130999999969,
          "cmd_pitch": 14.092315999999968
        },
        {
          "t": 1760,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.534580000000002,
          "real_pitch": 30.54262,
          "cmd_yaw": 14.427130999999969,
          "cmd_pitch": 13.492315999999969
        },
        {
          "t": 1780,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.89973,
          "real_pitch": 30.90777,
          "cmd_yaw": 13.82713099999997,
          "cmd_pitch": 12.892315999999969
        },
        {
          "t": 1800,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 31.25282,
          "real_pitch": 31.26086,
          "cmd_yaw": 13.22713099999997,
          "cmd_pitch": 12.29231599999997
        },
        {
          "t": 1820,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 31.59385,
          "real_pitch": 31.60189,
          "cmd_yaw": 12.62713099999997,
          "cmd_pitch": 11.69231599999997
        },
        {
          "t": 1840,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 31.92349,
          "real_pitch": 31.930860000000003,
          "cmd_yaw": 12.02713099999997,
          "cmd_pitch": 11.09231599999997
        },
        {
          "t": 1860,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 32.2404,
          "real_pitch": 32.24844,
          "cmd_yaw": 11.42713099999997,
          "cmd_pitch": 10.49231599999997
        },
        {
          "t": 1880,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 32.54592,
          "real_pitch": 32.553960000000004,
          "cmd_yaw": 10.827130999999971,
          "cmd_pitch": 9.89231599999997
        },
        {
          "t": 1900,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 32.83938,
          "real_pitch": 32.84742,
          "cmd_yaw": 10.227130999999972,
          "cmd_pitch": 9.292315999999971
        },
        {
          "t": 1920,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 33.12078,
          "real_pitch": 33.128820000000005,
          "cmd_yaw": 9.627130999999972,
          "cmd_pitch": 8.692315999999972
        },
        {
          "t": 1940,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 33.39012,
          "real_pitch": 33.398160000000004,
          "cmd_yaw": 9.027130999999972,
          "cmd_pitch": 8.092315999999972
        },
        {
          "t": 1960,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 33.647400000000005,
          "real_pitch": 33.65544,
          "cmd_yaw": 8.427130999999973,
          "cmd_pitch": 7.492315999999972
        },
        {
          "t": 1980,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 33.89329,
          "real_pitch": 33.90066,
          "cmd_yaw": 7.827130999999973,
          "cmd_pitch": 6.892315999999973
        },
        {
          "t": 2000,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 34.12645,
          "real_pitch": 34.13449,
          "cmd_yaw": 7.227130999999973,
          "cmd_pitch": 6.292315999999973
        },
        {
          "t": 2020,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 34.34755,
          "real_pitch": 34.35559,
          "cmd_yaw": 6.627130999999974,
          "cmd_pitch": 5.692315999999973
        },
        {
          "t": 2040,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 34.55726,
          "real_pitch": 34.56463,
          "cmd_yaw": 6.027130999999974,
          "cmd_pitch": 5.092315999999974
        },
        {
          "t": 2060,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 34.75424,
          "real_pitch": 34.762280000000004,
          "cmd_yaw": 5.427130999999974,
          "cmd_pitch": 4.492315999999974
        },
        {
          "t": 2080,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 34.93983,
          "real_pitch": 34.94787,
          "cmd_yaw": 4.827130999999975,
          "cmd_pitch": 3.8923159999999744
        },
        {
          "t": 2100,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 35.11336,
          "real_pitch": 35.12073,
          "cmd_yaw": 4.227130999999974,
          "cmd_pitch": 3.2923159999999743
        },
        {
          "t": 2120,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 35.27483,
          "real_pitch": 35.2822,
          "cmd_yaw": 3.627130999999974,
          "cmd_pitch": 2.692315999999974
        },
        {
          "t": 2140,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 35.42357,
          "real_pitch": 35.43161,
          "cmd_yaw": 3.027130999999974,
          "cmd_pitch": 2.092315999999974
        },
        {
          "t": 2160,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 35.56159,
          "real_pitch": 35.568960000000004,
          "cmd_yaw": 2.427130999999974,
          "cmd_pitch": 1.492315999999974
        },
        {
          "t": 2180,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 35.68688,
          "real_pitch": 35.694250000000004,
          "cmd_yaw": 1.8271309999999739,
          "cmd_pitch": 0.8923159999999739
        },
        {
          "t": 2200,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 35.800110000000004,
          "real_pitch": 35.80815,
          "cmd_yaw": 1.227130999999974,
          "cmd_pitch": 0.292315999999974
        },
        {
          "t": 2220,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 35.90128,
          "real_pitch": 35.90932,
          "cmd_yaw": 0.627130999999974,
          "cmd_pitch": -0.307684000000026
        },
        {
          "t": 2240,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 35.991060000000004,
          "real_pitch": 35.99843,
          "cmd_yaw": 0.027130999999974037,
          "cmd_pitch": -0.9076840000000259
        },
        {
          "t": 2260,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 36.068110000000004,
          "real_pitch": 36.07615,
          "cmd_yaw": -0.5728690000000259,
          "cmd_pitch": -1.507684000000026
        },
        {
          "t": 2280,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 36.13377,
          "real_pitch": 36.14114,
          "cmd_yaw": -1.1728690000000261,
          "cmd_pitch": -2.107684000000026
        },
        {
          "t": 2300,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 36.1867,
          "real_pitch": 36.19474,
          "cmd_yaw": -1.7728690000000262,
          "cmd_pitch": -2.707684000000026
        },
        {
          "t": 2320,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 36.22824,
          "real_pitch": 36.23628,
          "cmd_yaw": -2.3728690000000263,
          "cmd_pitch": -3.3076840000000263
        },
        {
          "t": 2340,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 36.25772,
          "real_pitch": 36.26576,
          "cmd_yaw": -2.9728690000000264,
          "cmd_pitch": -3.9076840000000264
        },
        {
          "t": 2360,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 36.27514,
          "real_pitch": 36.28318,
          "cmd_yaw": -3.572869000000026,
          "cmd_pitch": -4.507684000000026
        },
        {
          "t": 2380,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 36.2805,
          "real_pitch": 36.288540000000005,
          "cmd_yaw": -4.172869000000025,
          "cmd_pitch": -5.107684000000026
        },
        {
          "t": 2400,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 36.2738,
          "real_pitch": 36.28184,
          "cmd_yaw": -4.772869000000025,
          "cmd_pitch": -5.707684000000025
        },
        {
          "t": 2420,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 36.25504,
          "real_pitch": 36.26308,
          "cmd_yaw": -5.3728690000000245,
          "cmd_pitch": -6.307684000000025
        },
        {
          "t": 2440,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 36.22422,
          "real_pitch": 36.232260000000004,
          "cmd_yaw": -5.972869000000024,
          "cmd_pitch": -6.907684000000025
        },
        {
          "t": 2460,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 36.18201,
          "real_pitch": 36.19005,
          "cmd_yaw": -6.572869000000024,
          "cmd_pitch": -7.507684000000024
        },
        {
          "t": 2480,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 36.12707,
          "real_pitch": 36.135110000000005,
          "cmd_yaw": -7.1728690000000235,
          "cmd_pitch": -8.107684000000024
        },
        {
          "t": 2500,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 36.06074,
          "real_pitch": 36.068780000000004,
          "cmd_yaw": -7.772869000000023,
          "cmd_pitch": -8.707684000000024
        },
        {
          "t": 2520,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 35.982350000000004,
          "real_pitch": 35.98972,
          "cmd_yaw": -8.372869000000023,
          "cmd_pitch": -9.307684000000023
        },
        {
          "t": 2540,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 35.89123,
          "real_pitch": 35.89927,
          "cmd_yaw": -8.972869000000022,
          "cmd_pitch": -9.907684000000023
        },
        {
          "t": 2560,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 35.78872,
          "real_pitch": 35.79676,
          "cmd_yaw": -9.572869000000022,
          "cmd_pitch": -10.507684000000022
        },
        {
          "t": 2580,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 35.674150000000004,
          "real_pitch": 35.68219,
          "cmd_yaw": -10.172869000000022,
          "cmd_pitch": -11.107684000000022
        },
        {
          "t": 2600,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 35.54752,
          "real_pitch": 35.55556,
          "cmd_yaw": -10.033749000000048,
          "cmd_pitch": -10.984643999999994
        },
        {
          "t": 2620,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 35.40883,
          "real_pitch": 35.41687,
          "cmd_yaw": -9.708128999999962,
          "cmd_pitch": -10.659024000000008
        },
        {
          "t": 2640,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 35.25808,
          "real_pitch": 35.26612,
          "cmd_yaw": -9.358389000000022,
          "cmd_pitch": -10.309284000000025
        },
        {
          "t": 2660,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 35.09594,
          "real_pitch": 35.10331,
          "cmd_yaw": -8.984528999999986,
          "cmd_pitch": -9.935423999999989
        },
        {
          "t": 2680,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 34.92107,
          "real_pitch": 34.92911,
          "cmd_yaw": -8.591908999999992,
          "cmd_pitch": -9.537443999999999
        },
        {
          "t": 2700,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 34.73481,
          "real_pitch": 34.742850000000004,
          "cmd_yaw": -8.165789000000009,
          "cmd_pitch": -9.120704000000009
        },
        {
          "t": 2720,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 34.53984,
          "real_pitch": 34.54721,
          "cmd_yaw": -7.724929000000023,
          "cmd_pitch": -8.675824000000025
        },
        {
          "t": 2740,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 34.3375,
          "real_pitch": 34.34487,
          "cmd_yaw": -7.282728999999966,
          "cmd_pitch": -8.228263999999973
        },
        {
          "t": 2760,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 34.13248,
          "real_pitch": 34.13985,
          "cmd_yaw": -6.833829,
          "cmd_pitch": -7.783384000000003
        },
        {
          "t": 2780,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 33.92813,
          "real_pitch": 33.935500000000005,
          "cmd_yaw": -6.4077090000000165,
          "cmd_pitch": -7.35726400000002
        },
        {
          "t": 2800,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 33.72847,
          "real_pitch": 33.735170000000004,
          "cmd_yaw": -6.0030290000000175,
          "cmd_pitch": -6.952584000000021
        },
        {
          "t": 2820,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 33.53484,
          "real_pitch": 33.54154,
          "cmd_yaw": -5.631848999999994,
          "cmd_pitch": -6.576044000000001
        },
        {
          "t": 2840,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 33.350590000000004,
          "real_pitch": 33.35662,
          "cmd_yaw": -5.280769000000012,
          "cmd_pitch": -6.22898399999996
        },
        {
          "t": 2860,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 33.17438,
          "real_pitch": 33.18041,
          "cmd_yaw": -4.968549000000015,
          "cmd_pitch": -5.91140400000001
        },
        {
          "t": 2880,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 33.00822,
          "real_pitch": 33.014250000000004,
          "cmd_yaw": -4.6643689999999705,
          "cmd_pitch": -5.611244000000019
        },
        {
          "t": 2900,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 32.850770000000004,
          "real_pitch": 32.85613,
          "cmd_yaw": -4.392349000000015,
          "cmd_pitch": -5.339224000000021
        },
        {
          "t": 2920,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 32.70136,
          "real_pitch": 32.706720000000004,
          "cmd_yaw": -4.129709000000025,
          "cmd_pitch": -5.071223999999978
        },
        {
          "t": 2940,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 32.55999,
          "real_pitch": 32.56535,
          "cmd_yaw": -3.8791289999999834,
          "cmd_pitch": -4.824664000000032
        },
        {
          "t": 2960,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 32.42599,
          "real_pitch": 32.43068,
          "cmd_yaw": -3.6446289999999864,
          "cmd_pitch": -4.590163999999993
        },
        {
          "t": 2980,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 32.29802,
          "real_pitch": 32.30271,
          "cmd_yaw": -3.4208489999999956,
          "cmd_pitch": -4.361024000000006
        },
        {
          "t": 3000,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 32.17608,
          "real_pitch": 32.18077,
          "cmd_yaw": -3.201089000000016,
          "cmd_pitch": -4.145283999999966
        },
        {
          "t": 3020,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 32.06084,
          "real_pitch": 32.06486,
          "cmd_yaw": -2.993388999999985,
          "cmd_pitch": -3.937584000000035
        },
        {
          "t": 3040,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 31.950960000000002,
          "real_pitch": 31.954980000000003,
          "cmd_yaw": -2.803108999999998,
          "cmd_pitch": -3.741944000000009
        },
        {
          "t": 3060,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 31.84711,
          "real_pitch": 31.85046,
          "cmd_yaw": -2.615509000000023,
          "cmd_pitch": -3.5583640000000027
        },
        {
          "t": 3080,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 31.74795,
          "real_pitch": 31.7513,
          "cmd_yaw": -2.4439889999999935,
          "cmd_pitch": -3.3814839999999986
        },
        {
          "t": 3100,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 31.65482,
          "real_pitch": 31.658170000000002,
          "cmd_yaw": -2.2738089999999915,
          "cmd_pitch": -3.2153239999999936
        },
        {
          "t": 3120,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 31.566380000000002,
          "real_pitch": 31.56906,
          "cmd_yaw": -2.12372900000001,
          "cmd_pitch": -3.0652440000000123
        },
        {
          "t": 3140,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 31.48263,
          "real_pitch": 31.485310000000002,
          "cmd_yaw": -1.9749890000000137,
          "cmd_pitch": -2.9111439999999913
        },
        {
          "t": 3160,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 31.403570000000002,
          "real_pitch": 31.40625,
          "cmd_yaw": -1.8356289999999889,
          "cmd_pitch": -2.7758040000000133
        },
        {
          "t": 3180,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 31.32853,
          "real_pitch": 31.331210000000002,
          "cmd_yaw": -1.705649000000014,
          "cmd_pitch": -2.6458239999999886
        },
        {
          "t": 3200,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 31.25751,
          "real_pitch": 31.26019,
          "cmd_yaw": -1.5796889999999935,
          "cmd_pitch": -2.519864000000018
        },
        {
          "t": 3220,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 31.19051,
          "real_pitch": 31.192520000000002,
          "cmd_yaw": -1.4617689999999954,
          "cmd_pitch": -2.4019439999999985
        },
        {
          "t": 3240,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 31.12686,
          "real_pitch": 31.128870000000003,
          "cmd_yaw": -1.3518889999999986,
          "cmd_pitch": -2.2867040000000056
        },
        {
          "t": 3260,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 31.066560000000003,
          "real_pitch": 31.06857,
          "cmd_yaw": -1.2446890000000068,
          "cmd_pitch": -2.183524000000011
        },
        {
          "t": 3280,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 31.009610000000002,
          "real_pitch": 31.01162,
          "cmd_yaw": -1.1441890000000172,
          "cmd_pitch": -2.083023999999993
        },
        {
          "t": 3300,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.956010000000003,
          "real_pitch": 30.95735,
          "cmd_yaw": -1.0503890000000013,
          "cmd_pitch": -1.9892239999999983
        },
        {
          "t": 3320,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.904420000000002,
          "real_pitch": 30.90643,
          "cmd_yaw": -0.9632890000000088,
          "cmd_pitch": -1.8967640000000099
        },
        {
          "t": 3340,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.856180000000002,
          "real_pitch": 30.85819,
          "cmd_yaw": -0.8721689999999981,
          "cmd_pitch": -1.8150239999999922
        },
        {
          "t": 3360,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.81062,
          "real_pitch": 30.811960000000003,
          "cmd_yaw": -0.7957890000000049,
          "cmd_pitch": -1.734624000000002
        },
        {
          "t": 3380,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.76707,
          "real_pitch": 30.76841,
          "cmd_yaw": -0.7207489999999893,
          "cmd_pitch": -1.6542240000000188
        },
        {
          "t": 3400,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.726200000000002,
          "real_pitch": 30.72754,
          "cmd_yaw": -0.6457090000000022,
          "cmd_pitch": -1.583203999999979
        },
        {
          "t": 3420,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.687340000000003,
          "real_pitch": 30.68868,
          "cmd_yaw": -0.5800490000000152,
          "cmd_pitch": -1.5175440000000133
        },
        {
          "t": 3440,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.65049,
          "real_pitch": 30.65183,
          "cmd_yaw": -0.514389000000007,
          "cmd_pitch": -1.451884000000005
        },
        {
          "t": 3460,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.615650000000002,
          "real_pitch": 30.61699,
          "cmd_yaw": -0.45274899999999574,
          "cmd_pitch": -1.3902439999999938
        },
        {
          "t": 3480,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.58282,
          "real_pitch": 30.58416,
          "cmd_yaw": -0.39512900000000994,
          "cmd_pitch": -1.332624000000008
        },
        {
          "t": 3500,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.552,
          "real_pitch": 30.552670000000003,
          "cmd_yaw": -0.34152899999999986,
          "cmd_pitch": -1.279023999999998
        },
        {
          "t": 3520,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.52252,
          "real_pitch": 30.52319,
          "cmd_yaw": -0.2919489999999868,
          "cmd_pitch": -1.2240840000000173
        },
        {
          "t": 3540,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.49438,
          "real_pitch": 30.495720000000002,
          "cmd_yaw": -0.24102900000000316,
          "cmd_pitch": -1.177183999999981
        },
        {
          "t": 3560,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.46825,
          "real_pitch": 30.46892,
          "cmd_yaw": -0.1927889999999962,
          "cmd_pitch": -1.1343040000000197
        },
        {
          "t": 3580,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.442790000000002,
          "real_pitch": 30.44413,
          "cmd_yaw": -0.15258900000001174,
          "cmd_pitch": -1.0847239999999925
        },
        {
          "t": 3600,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.419340000000002,
          "real_pitch": 30.42001,
          "cmd_yaw": -0.10568900000001091,
          "cmd_pitch": -1.047204000000006
        },
        {
          "t": 3620,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.39723,
          "real_pitch": 30.3979,
          "cmd_yaw": -0.07084900000000116,
          "cmd_pitch": -1.0029840000000032
        },
        {
          "t": 3640,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.375790000000002,
          "real_pitch": 30.37646,
          "cmd_yaw": -0.0346689999999924,
          "cmd_pitch": -0.9708239999999915
        },
        {
          "t": 3660,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.355690000000003,
          "real_pitch": 30.356360000000002,
          "cmd_yaw": 0.004190999999985956,
          "cmd_pitch": -0.9319640000000131
        },
        {
          "t": 3680,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.336930000000002,
          "real_pitch": 30.337600000000002,
          "cmd_yaw": 0.036350999999990585,
          "cmd_pitch": -0.8998040000000085
        },
        {
          "t": 3700,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.31884,
          "real_pitch": 30.31951,
          "cmd_yaw": 0.0658309999999972,
          "cmd_pitch": -0.8703240000000019
        },
        {
          "t": 3720,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.30142,
          "real_pitch": 30.30209,
          "cmd_yaw": 0.09799100000000183,
          "cmd_pitch": -0.8381639999999972
        },
        {
          "t": 3740,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.28534,
          "real_pitch": 30.28601,
          "cmd_yaw": 0.12881100000000745,
          "cmd_pitch": -0.8073439999999916
        },
        {
          "t": 3760,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.269930000000002,
          "real_pitch": 30.2706,
          "cmd_yaw": 0.1529309999999896,
          "cmd_pitch": -0.7832240000000095
        },
        {
          "t": 3780,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.255860000000002,
          "real_pitch": 30.25653,
          "cmd_yaw": 0.1797309999999911,
          "cmd_pitch": -0.756424000000008
        },
        {
          "t": 3800,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.24179,
          "real_pitch": 30.24246,
          "cmd_yaw": 0.19983099999999754,
          "cmd_pitch": -0.7363240000000015
        },
        {
          "t": 3820,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.22906,
          "real_pitch": 30.22973,
          "cmd_yaw": 0.22797099999999804,
          "cmd_pitch": -0.708184000000001
        },
        {
          "t": 3840,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.217000000000002,
          "real_pitch": 30.217000000000002,
          "cmd_yaw": 0.24539100000000647,
          "cmd_pitch": -0.6907639999999926
        },
        {
          "t": 3860,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.20561,
          "real_pitch": 30.20561,
          "cmd_yaw": 0.2654909999999845,
          "cmd_pitch": -0.6653040000000185
        },
        {
          "t": 3880,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.19422,
          "real_pitch": 30.19489,
          "cmd_yaw": 0.28425100000001324,
          "cmd_pitch": -0.6505639999999868
        },
        {
          "t": 3900,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.18417,
          "real_pitch": 30.18417,
          "cmd_yaw": 0.3070309999999893,
          "cmd_pitch": -0.6331440000000068
        },
        {
          "t": 3920,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.174120000000002,
          "real_pitch": 30.174120000000002,
          "cmd_yaw": 0.3190909999999946,
          "cmd_pitch": -0.6117040000000085
        },
        {
          "t": 3940,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.164740000000002,
          "real_pitch": 30.16541,
          "cmd_yaw": 0.3391909999999939,
          "cmd_pitch": -0.5956240000000061
        },
        {
          "t": 3960,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.15603,
          "real_pitch": 30.15603,
          "cmd_yaw": 0.3539309999999972,
          "cmd_pitch": -0.5862439999999989
        },
        {
          "t": 3980,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.14799,
          "real_pitch": 30.14799,
          "cmd_yaw": 0.3673310000000015,
          "cmd_pitch": -0.5634640000000015
        },
        {
          "t": 4000,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.139950000000002,
          "real_pitch": 30.139950000000002,
          "cmd_yaw": 0.3793910000000068,
          "cmd_pitch": -0.5554239999999933
        },
        {
          "t": 4020,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.13258,
          "real_pitch": 30.13258,
          "cmd_yaw": 0.3954709999999807,
          "cmd_pitch": -0.5393440000000194
        },
        {
          "t": 4040,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.125210000000003,
          "real_pitch": 30.125210000000003,
          "cmd_yaw": 0.4061910000000083,
          "cmd_pitch": -0.5286239999999918
        },
        {
          "t": 4060,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.11851,
          "real_pitch": 30.11851,
          "cmd_yaw": 0.4209309999999832,
          "cmd_pitch": -0.5138840000000169
        },
        {
          "t": 4080,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.11248,
          "real_pitch": 30.11248,
          "cmd_yaw": 0.43031100000001177,
          "cmd_pitch": -0.5045039999999883
        },
        {
          "t": 4100,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.106450000000002,
          "real_pitch": 30.106450000000002,
          "cmd_yaw": 0.4383509999999916,
          "cmd_pitch": -0.4964640000000084
        },
        {
          "t": 4120,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.10042,
          "real_pitch": 30.10042,
          "cmd_yaw": 0.4504109999999898,
          "cmd_pitch": -0.4844040000000102
        },
        {
          "t": 4140,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.09506,
          "real_pitch": 30.09506,
          "cmd_yaw": 0.4624710000000164,
          "cmd_pitch": -0.4723439999999836
        },
        {
          "t": 4160,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.0897,
          "real_pitch": 30.09037,
          "cmd_yaw": 0.46917099999999723,
          "cmd_pitch": -0.4656440000000028
        },
        {
          "t": 4180,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.08501,
          "real_pitch": 30.08568,
          "cmd_yaw": 0.4798909999999964,
          "cmd_pitch": -0.46028399999999964
        },
        {
          "t": 4200,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.08032,
          "real_pitch": 30.08099,
          "cmd_yaw": 0.48525099999999954,
          "cmd_pitch": -0.45090399999999947
        },
        {
          "t": 4220,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.0763,
          "real_pitch": 30.0763,
          "cmd_yaw": 0.4946309999999997,
          "cmd_pitch": -0.4415239999999993
        },
        {
          "t": 4240,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.072280000000003,
          "real_pitch": 30.072280000000003,
          "cmd_yaw": 0.49865100000000384,
          "cmd_pitch": -0.43214399999999914
        },
        {
          "t": 4260,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.068260000000002,
          "real_pitch": 30.06893,
          "cmd_yaw": 0.5066909999999766,
          "cmd_pitch": -0.42812400000002343
        },
        {
          "t": 4280,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.06491,
          "real_pitch": 30.06491,
          "cmd_yaw": 0.514730999999999,
          "cmd_pitch": -0.425443999999997
        },
        {
          "t": 4300,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.06156,
          "real_pitch": 30.06156,
          "cmd_yaw": 0.5174110000000042,
          "cmd_pitch": -0.4133839999999988
        },
        {
          "t": 4320,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.058210000000003,
          "real_pitch": 30.058210000000003,
          "cmd_yaw": 0.5241110000000063,
          "cmd_pitch": -0.4107039999999937
        },
        {
          "t": 4340,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.05486,
          "real_pitch": 30.05486,
          "cmd_yaw": 0.53081099999998,
          "cmd_pitch": -0.40400400000001996
        },
        {
          "t": 4360,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.05218,
          "real_pitch": 30.05218,
          "cmd_yaw": 0.5375110000000035,
          "cmd_pitch": -0.3973039999999965
        },
        {
          "t": 4380,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.049500000000002,
          "real_pitch": 30.049500000000002,
          "cmd_yaw": 0.5388510000000096,
          "cmd_pitch": -0.3959639999999904
        },
        {
          "t": 4400,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.04682,
          "real_pitch": 30.04682,
          "cmd_yaw": 0.5442109999999843,
          "cmd_pitch": -0.39060400000001566
        },
        {
          "t": 4420,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.044140000000002,
          "real_pitch": 30.044140000000002,
          "cmd_yaw": 0.5495710000000088,
          "cmd_pitch": -0.3852439999999912
        },
        {
          "t": 4440,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.04146,
          "real_pitch": 30.04213,
          "cmd_yaw": 0.5549309999999835,
          "cmd_pitch": -0.3798840000000165
        },
        {
          "t": 4460,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.039450000000002,
          "real_pitch": 30.039450000000002,
          "cmd_yaw": 0.560291000000008,
          "cmd_pitch": -0.37988399999998806
        },
        {
          "t": 4480,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.03744,
          "real_pitch": 30.03744,
          "cmd_yaw": 0.5602909999999867,
          "cmd_pitch": -0.3705040000000163
        },
        {
          "t": 4500,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.03543,
          "real_pitch": 30.03543,
          "cmd_yaw": 0.5643110000000121,
          "cmd_pitch": -0.3705039999999879
        },
        {
          "t": 4520,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.03342,
          "real_pitch": 30.03342,
          "cmd_yaw": 0.5683309999999878,
          "cmd_pitch": -0.3664840000000122
        },
        {
          "t": 4540,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.03141,
          "real_pitch": 30.03208,
          "cmd_yaw": 0.5723510000000133,
          "cmd_pitch": -0.36246399999998674
        },
        {
          "t": 4560,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.030070000000002,
          "real_pitch": 30.030070000000002,
          "cmd_yaw": 0.576370999999989,
          "cmd_pitch": -0.36380400000000707
        },
        {
          "t": 4580,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.02806,
          "real_pitch": 30.02873,
          "cmd_yaw": 0.57503099999999,
          "cmd_pitch": -0.355764000000013
        },
        {
          "t": 4600,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.02672,
          "real_pitch": 30.02672,
          "cmd_yaw": 0.5830710000000124,
          "cmd_pitch": -0.3571039999999836
        },
        {
          "t": 4620,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.025380000000002,
          "real_pitch": 30.025380000000002,
          "cmd_yaw": 0.5817309999999921,
          "cmd_pitch": -0.34906400000001087
        },
        {
          "t": 4640,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.02404,
          "real_pitch": 30.02404,
          "cmd_yaw": 0.5844109999999901,
          "cmd_pitch": -0.3504040000000099
        },
        {
          "t": 4660,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.0227,
          "real_pitch": 30.0227,
          "cmd_yaw": 0.5870910000000166,
          "cmd_pitch": -0.34772399999998344
        },
        {
          "t": 4680,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.02136,
          "real_pitch": 30.02136,
          "cmd_yaw": 0.5897709999999933,
          "cmd_pitch": -0.34504400000000673
        },
        {
          "t": 4700,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.020690000000002,
          "real_pitch": 30.020690000000002,
          "cmd_yaw": 0.5924509999999913,
          "cmd_pitch": -0.3423640000000087
        },
        {
          "t": 4720,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.01935,
          "real_pitch": 30.01935,
          "cmd_yaw": 0.5897709999999933,
          "cmd_pitch": -0.34504400000000673
        },
        {
          "t": 4740,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.01801,
          "real_pitch": 30.01868,
          "cmd_yaw": 0.5964710000000167,
          "cmd_pitch": -0.33834399999998327
        },
        {
          "t": 4760,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.01734,
          "real_pitch": 30.01734,
          "cmd_yaw": 0.5991509999999934,
          "cmd_pitch": -0.3410240000000026
        },
        {
          "t": 4780,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.01667,
          "real_pitch": 30.01667,
          "cmd_yaw": 0.5964709999999954,
          "cmd_pitch": -0.33432400000000756
        },
        {
          "t": 4800,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.015330000000002,
          "real_pitch": 30.015330000000002,
          "cmd_yaw": 0.5978109999999944,
          "cmd_pitch": -0.3370040000000056
        },
        {
          "t": 4820,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.014660000000003,
          "real_pitch": 30.014660000000003,
          "cmd_yaw": 0.6045109999999895,
          "cmd_pitch": -0.33030400000001053
        },
        {
          "t": 4840,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.01399,
          "real_pitch": 30.01399,
          "cmd_yaw": 0.6018309999999915,
          "cmd_pitch": -0.33298400000000855
        },
        {
          "t": 4860,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.01332,
          "real_pitch": 30.01332,
          "cmd_yaw": 0.6031710000000189,
          "cmd_pitch": -0.3316439999999811
        },
        {
          "t": 4880,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.01265,
          "real_pitch": 30.01265,
          "cmd_yaw": 0.6045109999999966,
          "cmd_pitch": -0.33030400000000343
        },
        {
          "t": 4900,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.01198,
          "real_pitch": 30.01198,
          "cmd_yaw": 0.6058509999999956,
          "cmd_pitch": -0.3289640000000044
        },
        {
          "t": 4920,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.01131,
          "real_pitch": 30.01131,
          "cmd_yaw": 0.6071909999999946,
          "cmd_pitch": -0.3276240000000054
        },
        {
          "t": 4940,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.010640000000002,
          "real_pitch": 30.010640000000002,
          "cmd_yaw": 0.6085309999999936,
          "cmd_pitch": -0.3262840000000064
        },
        {
          "t": 4960,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.009970000000003,
          "real_pitch": 30.009970000000003,
          "cmd_yaw": 0.6098709999999926,
          "cmd_pitch": -0.3249440000000074
        },
        {
          "t": 4980,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.0093,
          "real_pitch": 30.0093,
          "cmd_yaw": 0.6112109999999916,
          "cmd_pitch": -0.3236040000000084
        },
        {
          "t": 5000,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.0093,
          "real_pitch": 30.0093,
          "cmd_yaw": 0.612551000000019,
          "cmd_pitch": -0.32226399999998095
        },
        {
          "t": 5020,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00863,
          "real_pitch": 30.00863,
          "cmd_yaw": 0.6085310000000007,
          "cmd_pitch": -0.3262839999999993
        },
        {
          "t": 5040,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00796,
          "real_pitch": 30.00796,
          "cmd_yaw": 0.6138909999999967,
          "cmd_pitch": -0.32092400000000326
        },
        {
          "t": 5060,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00729,
          "real_pitch": 30.00729,
          "cmd_yaw": 0.6152309999999958,
          "cmd_pitch": -0.31958400000000425
        },
        {
          "t": 5080,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00729,
          "real_pitch": 30.00729,
          "cmd_yaw": 0.6165709999999948,
          "cmd_pitch": -0.31824400000000524
        },
        {
          "t": 5100,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00662,
          "real_pitch": 30.00662,
          "cmd_yaw": 0.6125509999999977,
          "cmd_pitch": -0.32226400000000227
        },
        {
          "t": 5120,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00662,
          "real_pitch": 30.00662,
          "cmd_yaw": 0.6179109999999938,
          "cmd_pitch": -0.31690400000000624
        },
        {
          "t": 5140,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.005950000000002,
          "real_pitch": 30.005950000000002,
          "cmd_yaw": 0.6138909999999967,
          "cmd_pitch": -0.32092400000000326
        },
        {
          "t": 5160,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.005950000000002,
          "real_pitch": 30.005950000000002,
          "cmd_yaw": 0.6192509999999928,
          "cmd_pitch": -0.3155640000000072
        },
        {
          "t": 5180,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.005280000000003,
          "real_pitch": 30.005280000000003,
          "cmd_yaw": 0.6152309999999958,
          "cmd_pitch": -0.31958400000000425
        },
        {
          "t": 5200,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.005280000000003,
          "real_pitch": 30.005280000000003,
          "cmd_yaw": 0.6205909999999918,
          "cmd_pitch": -0.3142240000000082
        },
        {
          "t": 5220,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00461,
          "real_pitch": 30.00461,
          "cmd_yaw": 0.6165709999999948,
          "cmd_pitch": -0.31824400000000524
        },
        {
          "t": 5240,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00461,
          "real_pitch": 30.00461,
          "cmd_yaw": 0.6219310000000192,
          "cmd_pitch": -0.3128839999999808
        },
        {
          "t": 5260,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00461,
          "real_pitch": 30.00461,
          "cmd_yaw": 0.6179110000000009,
          "cmd_pitch": -0.31690399999999913
        },
        {
          "t": 5280,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00394,
          "real_pitch": 30.00394,
          "cmd_yaw": 0.6179110000000009,
          "cmd_pitch": -0.31690399999999913
        },
        {
          "t": 5300,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00394,
          "real_pitch": 30.00394,
          "cmd_yaw": 0.6232709999999969,
          "cmd_pitch": -0.3115440000000031
        },
        {
          "t": 5320,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00394,
          "real_pitch": 30.00394,
          "cmd_yaw": 0.6192509999999999,
          "cmd_pitch": -0.3155640000000001
        },
        {
          "t": 5340,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00327,
          "real_pitch": 30.00327,
          "cmd_yaw": 0.6192509999999999,
          "cmd_pitch": -0.3155640000000001
        },
        {
          "t": 5360,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00327,
          "real_pitch": 30.00327,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": -0.3102040000000041
        },
        {
          "t": 5380,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00327,
          "real_pitch": 30.00327,
          "cmd_yaw": 0.6205909999999989,
          "cmd_pitch": -0.3142240000000011
        },
        {
          "t": 5400,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00327,
          "real_pitch": 30.00327,
          "cmd_yaw": 0.6205909999999989,
          "cmd_pitch": -0.3142240000000011
        },
        {
          "t": 5420,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.0026,
          "real_pitch": 30.0026,
          "cmd_yaw": 0.6205909999999989,
          "cmd_pitch": -0.3142240000000011
        },
        {
          "t": 5440,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.0026,
          "real_pitch": 30.0026,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5460,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.0026,
          "real_pitch": 30.0026,
          "cmd_yaw": 0.6219309999999979,
          "cmd_pitch": -0.3128840000000021
        },
        {
          "t": 5480,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.0026,
          "real_pitch": 30.0026,
          "cmd_yaw": 0.6219309999999979,
          "cmd_pitch": -0.3128840000000021
        },
        {
          "t": 5500,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.0026,
          "real_pitch": 30.0026,
          "cmd_yaw": 0.6219309999999979,
          "cmd_pitch": -0.3128840000000021
        },
        {
          "t": 5520,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00193,
          "real_pitch": 30.00193,
          "cmd_yaw": 0.6219309999999979,
          "cmd_pitch": -0.3128840000000021
        },
        {
          "t": 5540,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00193,
          "real_pitch": 30.00193,
          "cmd_yaw": 0.6272909999999939,
          "cmd_pitch": -0.30752400000000607
        },
        {
          "t": 5560,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00193,
          "real_pitch": 30.00193,
          "cmd_yaw": 0.6232709999999969,
          "cmd_pitch": -0.3115440000000031
        },
        {
          "t": 5580,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00193,
          "real_pitch": 30.00193,
          "cmd_yaw": 0.6232709999999969,
          "cmd_pitch": -0.3115440000000031
        },
        {
          "t": 5600,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00193,
          "real_pitch": 30.00193,
          "cmd_yaw": 0.6232709999999969,
          "cmd_pitch": -0.3115440000000031
        },
        {
          "t": 5620,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00193,
          "real_pitch": 30.00193,
          "cmd_yaw": 0.6232709999999969,
          "cmd_pitch": -0.3115440000000031
        },
        {
          "t": 5640,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.001260000000002,
          "real_pitch": 30.001260000000002,
          "cmd_yaw": 0.6232709999999969,
          "cmd_pitch": -0.3115440000000031
        },
        {
          "t": 5660,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.001260000000002,
          "real_pitch": 30.001260000000002,
          "cmd_yaw": 0.628630999999993,
          "cmd_pitch": -0.30618400000000706
        },
        {
          "t": 5680,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.001260000000002,
          "real_pitch": 30.001260000000002,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": -0.3102040000000041
        },
        {
          "t": 5700,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.001260000000002,
          "real_pitch": 30.001260000000002,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": -0.3102040000000041
        },
        {
          "t": 5720,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.001260000000002,
          "real_pitch": 30.001260000000002,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": -0.3102040000000041
        },
        {
          "t": 5740,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.001260000000002,
          "real_pitch": 30.001260000000002,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": -0.3102040000000041
        },
        {
          "t": 5760,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.001260000000002,
          "real_pitch": 30.001260000000002,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": -0.3102040000000041
        },
        {
          "t": 5780,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.001260000000002,
          "real_pitch": 30.001260000000002,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": -0.3102040000000041
        },
        {
          "t": 5800,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.001260000000002,
          "real_pitch": 30.001260000000002,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": -0.3102040000000041
        },
        {
          "t": 5820,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.001260000000002,
          "real_pitch": 30.001260000000002,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": -0.3102040000000041
        },
        {
          "t": 5840,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": -0.3102040000000041
        },
        {
          "t": 5860,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.629970999999992,
          "cmd_pitch": -0.30484400000000805
        },
        {
          "t": 5880,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5900,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5920,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5940,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5960,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5980,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 6000,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3088640000000051
        }
      ]
    },
    {
      "id": "d50_diag_current",
      "name": "50° диагональ · текущий ff",
      "cfg": {
        "stepDeg": 50,
        "diagonal": true,
        "controlLaw": "ff",
        "durationMs": 6000
      },
      "notes": "Текущий закон (production-совместимый ff), калиброванные константы.",
      "metrics": {
        "overshootX": 6.23913,
        "overshootZ": 6.24717,
        "finalErrX": -0.00344,
        "finalErrZ": -0.00344,
        "cmdFlip": 3,
        "TV": 162.82944,
        "maxDeviationFromLine": 0.106596,
        "deviationAtMs": 200,
        "numberOfZSignChanges": 2,
        "settleMs": 4500,
        "T_phys": 1997.666667
      },
      "theory": {
        "T_min": 1997.666667,
        "T_move": 1816.666667,
        "deadTimeMs": 181,
        "regime": "trapezoid",
        "a_eff": 200,
        "platform": "rk3588_mali"
      },
      "samples": [
        {
          "t": 0,
          "expected_yaw": 0,
          "expected_pitch": 0,
          "real_yaw": -0.01273,
          "real_pitch": 0.006030000000000001,
          "cmd_yaw": 0.627131,
          "cmd_pitch": -0.307684
        },
        {
          "t": 20,
          "expected_yaw": 0.04,
          "expected_pitch": 0.04,
          "real_yaw": -0.02479,
          "real_pitch": 0.012060000000000001,
          "cmd_yaw": 1.0489709999999999,
          "cmd_pitch": -0.03592400000000001
        },
        {
          "t": 40,
          "expected_yaw": 0.16,
          "expected_pitch": 0.16,
          "real_yaw": -0.03752,
          "real_pitch": 0.01876,
          "cmd_yaw": 1.648971,
          "cmd_pitch": 0.564076
        },
        {
          "t": 60,
          "expected_yaw": 0.36,
          "expected_pitch": 0.36,
          "real_yaw": -0.05025,
          "real_pitch": 0.02479,
          "cmd_yaw": 2.248971,
          "cmd_pitch": 1.1640759999999999
        },
        {
          "t": 80,
          "expected_yaw": 0.64,
          "expected_pitch": 0.64,
          "real_yaw": -0.06298000000000001,
          "real_pitch": 0.03082,
          "cmd_yaw": 2.848971,
          "cmd_pitch": 1.7640759999999998
        },
        {
          "t": 100,
          "expected_yaw": 1,
          "expected_pitch": 1,
          "real_yaw": -0.07437,
          "real_pitch": 0.03685,
          "cmd_yaw": 3.4489710000000002,
          "cmd_pitch": 2.364076
        },
        {
          "t": 120,
          "expected_yaw": 1.44,
          "expected_pitch": 1.44,
          "real_yaw": -0.08509,
          "real_pitch": 0.042210000000000004,
          "cmd_yaw": 4.048971000000001,
          "cmd_pitch": 2.964076
        },
        {
          "t": 140,
          "expected_yaw": 1.9600000000000004,
          "expected_pitch": 1.9600000000000004,
          "real_yaw": -0.09179,
          "real_pitch": 0.04757,
          "cmd_yaw": 4.648971,
          "cmd_pitch": 3.564076
        },
        {
          "t": 160,
          "expected_yaw": 2.5500000000000003,
          "expected_pitch": 2.5500000000000003,
          "real_yaw": -0.09246,
          "real_pitch": 0.05494,
          "cmd_yaw": 5.248971,
          "cmd_pitch": 4.164076
        },
        {
          "t": 180,
          "expected_yaw": 3.15,
          "expected_pitch": 3.15,
          "real_yaw": -0.08509,
          "real_pitch": 0.06566,
          "cmd_yaw": 5.848971,
          "cmd_pitch": 4.764075999999999
        },
        {
          "t": 200,
          "expected_yaw": 3.7500000000000004,
          "expected_pitch": 3.7500000000000004,
          "real_yaw": -0.06767000000000001,
          "real_pitch": 0.08308,
          "cmd_yaw": 6.448970999999999,
          "cmd_pitch": 5.364075999999999
        },
        {
          "t": 220,
          "expected_yaw": 4.35,
          "expected_pitch": 4.35,
          "real_yaw": -0.03953,
          "real_pitch": 0.10921,
          "cmd_yaw": 7.048970999999999,
          "cmd_pitch": 5.964075999999999
        },
        {
          "t": 240,
          "expected_yaw": 4.949999999999999,
          "expected_pitch": 4.949999999999999,
          "real_yaw": 0.00134,
          "real_pitch": 0.14606,
          "cmd_yaw": 7.648970999999999,
          "cmd_pitch": 6.564075999999998
        },
        {
          "t": 260,
          "expected_yaw": 5.550000000000001,
          "expected_pitch": 5.550000000000001,
          "real_yaw": 0.05427,
          "real_pitch": 0.19497,
          "cmd_yaw": 8.248970999999997,
          "cmd_pitch": 7.164075999999998
        },
        {
          "t": 280,
          "expected_yaw": 6.15,
          "expected_pitch": 6.15,
          "real_yaw": 0.11993000000000001,
          "real_pitch": 0.25661,
          "cmd_yaw": 8.848970999999999,
          "cmd_pitch": 7.7640759999999975
        },
        {
          "t": 300,
          "expected_yaw": 6.75,
          "expected_pitch": 6.75,
          "real_yaw": 0.19832,
          "real_pitch": 0.33098,
          "cmd_yaw": 9.448970999999998,
          "cmd_pitch": 8.364075999999997
        },
        {
          "t": 320,
          "expected_yaw": 7.3500000000000005,
          "expected_pitch": 7.3500000000000005,
          "real_yaw": 0.28743,
          "real_pitch": 0.41808,
          "cmd_yaw": 10.048970999999998,
          "cmd_pitch": 8.964075999999997
        },
        {
          "t": 340,
          "expected_yaw": 7.950000000000001,
          "expected_pitch": 7.950000000000001,
          "real_yaw": 0.3886,
          "real_pitch": 0.51724,
          "cmd_yaw": 10.648970999999998,
          "cmd_pitch": 9.564075999999996
        },
        {
          "t": 360,
          "expected_yaw": 8.55,
          "expected_pitch": 8.55,
          "real_yaw": 0.50116,
          "real_pitch": 0.6277900000000001,
          "cmd_yaw": 11.248970999999997,
          "cmd_pitch": 10.164075999999996
        },
        {
          "t": 380,
          "expected_yaw": 9.15,
          "expected_pitch": 9.15,
          "real_yaw": 0.62511,
          "real_pitch": 0.74973,
          "cmd_yaw": 11.848970999999997,
          "cmd_pitch": 10.764075999999996
        },
        {
          "t": 400,
          "expected_yaw": 9.75,
          "expected_pitch": 9.75,
          "real_yaw": 0.7604500000000001,
          "real_pitch": 0.8830600000000001,
          "cmd_yaw": 12.448970999999997,
          "cmd_pitch": 11.364075999999995
        },
        {
          "t": 420,
          "expected_yaw": 10.350000000000001,
          "expected_pitch": 10.350000000000001,
          "real_yaw": 0.90718,
          "real_pitch": 1.0277800000000001,
          "cmd_yaw": 13.048970999999996,
          "cmd_pitch": 11.964075999999995
        },
        {
          "t": 440,
          "expected_yaw": 10.950000000000001,
          "expected_pitch": 10.950000000000001,
          "real_yaw": 1.06597,
          "real_pitch": 1.18389,
          "cmd_yaw": 13.648970999999996,
          "cmd_pitch": 12.564075999999995
        },
        {
          "t": 460,
          "expected_yaw": 11.55,
          "expected_pitch": 11.55,
          "real_yaw": 1.23682,
          "real_pitch": 1.35139,
          "cmd_yaw": 14.248970999999996,
          "cmd_pitch": 13.164075999999994
        },
        {
          "t": 480,
          "expected_yaw": 12.149999999999999,
          "expected_pitch": 12.149999999999999,
          "real_yaw": 1.41906,
          "real_pitch": 1.53095,
          "cmd_yaw": 14.848970999999995,
          "cmd_pitch": 13.764075999999994
        },
        {
          "t": 500,
          "expected_yaw": 12.75,
          "expected_pitch": 12.75,
          "real_yaw": 1.6147,
          "real_pitch": 1.7225700000000002,
          "cmd_yaw": 15.448970999999995,
          "cmd_pitch": 14.364075999999994
        },
        {
          "t": 520,
          "expected_yaw": 13.35,
          "expected_pitch": 13.35,
          "real_yaw": 1.82173,
          "real_pitch": 1.92692,
          "cmd_yaw": 16.048970999999995,
          "cmd_pitch": 14.964075999999993
        },
        {
          "t": 540,
          "expected_yaw": 13.950000000000001,
          "expected_pitch": 13.950000000000001,
          "real_yaw": 2.04082,
          "real_pitch": 2.1426600000000002,
          "cmd_yaw": 16.648970999999992,
          "cmd_pitch": 15.564075999999993
        },
        {
          "t": 560,
          "expected_yaw": 14.55,
          "expected_pitch": 14.55,
          "real_yaw": 2.27197,
          "real_pitch": 2.37113,
          "cmd_yaw": 17.248970999999994,
          "cmd_pitch": 16.164075999999994
        },
        {
          "t": 580,
          "expected_yaw": 15.149999999999999,
          "expected_pitch": 15.149999999999999,
          "real_yaw": 2.51518,
          "real_pitch": 2.61099,
          "cmd_yaw": 17.848970999999995,
          "cmd_pitch": 16.764075999999996
        },
        {
          "t": 600,
          "expected_yaw": 15.749999999999998,
          "expected_pitch": 15.749999999999998,
          "real_yaw": 2.7704500000000003,
          "real_pitch": 2.8635800000000002,
          "cmd_yaw": 18.448970999999997,
          "cmd_pitch": 17.364075999999997
        },
        {
          "t": 620,
          "expected_yaw": 16.35,
          "expected_pitch": 16.35,
          "real_yaw": 3.03778,
          "real_pitch": 3.12756,
          "cmd_yaw": 19.048970999999998,
          "cmd_pitch": 17.964076
        },
        {
          "t": 640,
          "expected_yaw": 16.95,
          "expected_pitch": 16.95,
          "real_yaw": 3.3165,
          "real_pitch": 3.40427,
          "cmd_yaw": 19.648971,
          "cmd_pitch": 18.564076
        },
        {
          "t": 660,
          "expected_yaw": 17.55,
          "expected_pitch": 17.55,
          "real_yaw": 3.60795,
          "real_pitch": 3.69237,
          "cmd_yaw": 20.248971,
          "cmd_pitch": 19.164076
        },
        {
          "t": 680,
          "expected_yaw": 18.15,
          "expected_pitch": 18.15,
          "real_yaw": 3.91079,
          "real_pitch": 3.99186,
          "cmd_yaw": 20.848971000000002,
          "cmd_pitch": 19.764076000000003
        },
        {
          "t": 700,
          "expected_yaw": 18.749999999999996,
          "expected_pitch": 18.749999999999996,
          "real_yaw": 4.22569,
          "real_pitch": 4.30408,
          "cmd_yaw": 21.448971000000004,
          "cmd_pitch": 20.364076000000004
        },
        {
          "t": 720,
          "expected_yaw": 19.349999999999998,
          "expected_pitch": 19.349999999999998,
          "real_yaw": 4.55265,
          "real_pitch": 4.62836,
          "cmd_yaw": 22.048971000000005,
          "cmd_pitch": 20.964076000000006
        },
        {
          "t": 740,
          "expected_yaw": 19.95,
          "expected_pitch": 19.95,
          "real_yaw": 4.89167,
          "real_pitch": 4.96403,
          "cmd_yaw": 22.648971000000007,
          "cmd_pitch": 21.564076000000007
        },
        {
          "t": 760,
          "expected_yaw": 20.55,
          "expected_pitch": 20.55,
          "real_yaw": 5.24275,
          "real_pitch": 5.31243,
          "cmd_yaw": 23.248971000000008,
          "cmd_pitch": 22.16407600000001
        },
        {
          "t": 780,
          "expected_yaw": 21.15,
          "expected_pitch": 21.15,
          "real_yaw": 5.6058900000000005,
          "real_pitch": 5.67222,
          "cmd_yaw": 23.84897100000001,
          "cmd_pitch": 22.76407600000001
        },
        {
          "t": 800,
          "expected_yaw": 21.75,
          "expected_pitch": 21.75,
          "real_yaw": 5.98109,
          "real_pitch": 6.0440700000000005,
          "cmd_yaw": 24.44897100000001,
          "cmd_pitch": 23.36407600000001
        },
        {
          "t": 820,
          "expected_yaw": 22.349999999999998,
          "expected_pitch": 22.349999999999998,
          "real_yaw": 6.36835,
          "real_pitch": 6.42798,
          "cmd_yaw": 25.048971000000012,
          "cmd_pitch": 23.964076000000013
        },
        {
          "t": 840,
          "expected_yaw": 22.95,
          "expected_pitch": 22.95,
          "real_yaw": 6.767,
          "real_pitch": 6.82462,
          "cmd_yaw": 25.648971000000014,
          "cmd_pitch": 24.564076000000014
        },
        {
          "t": 860,
          "expected_yaw": 23.549999999999997,
          "expected_pitch": 23.549999999999997,
          "real_yaw": 7.178380000000001,
          "real_pitch": 7.2326500000000005,
          "cmd_yaw": 26.248971000000015,
          "cmd_pitch": 25.164076000000016
        },
        {
          "t": 880,
          "expected_yaw": 24.15,
          "expected_pitch": 24.15,
          "real_yaw": 7.6011500000000005,
          "real_pitch": 7.6527400000000005,
          "cmd_yaw": 26.848971000000017,
          "cmd_pitch": 25.764076000000017
        },
        {
          "t": 900,
          "expected_yaw": 24.75,
          "expected_pitch": 24.75,
          "real_yaw": 8.03665,
          "real_pitch": 8.08489,
          "cmd_yaw": 27.448971000000018,
          "cmd_pitch": 26.36407600000002
        },
        {
          "t": 920,
          "expected_yaw": 25.35,
          "expected_pitch": 25.35,
          "real_yaw": 8.48354,
          "real_pitch": 8.52843,
          "cmd_yaw": 28.04897100000002,
          "cmd_pitch": 26.96407600000002
        },
        {
          "t": 940,
          "expected_yaw": 25.95,
          "expected_pitch": 25.95,
          "real_yaw": 8.942490000000001,
          "real_pitch": 8.9847,
          "cmd_yaw": 28.64897100000002,
          "cmd_pitch": 27.56407600000002
        },
        {
          "t": 960,
          "expected_yaw": 26.549999999999997,
          "expected_pitch": 26.549999999999997,
          "real_yaw": 9.4135,
          "real_pitch": 9.45303,
          "cmd_yaw": 29.248971000000022,
          "cmd_pitch": 28.164076000000023
        },
        {
          "t": 980,
          "expected_yaw": 27.15,
          "expected_pitch": 27.15,
          "real_yaw": 9.89657,
          "real_pitch": 9.93275,
          "cmd_yaw": 29.848971000000024,
          "cmd_pitch": 28.764076000000024
        },
        {
          "t": 1000,
          "expected_yaw": 27.75,
          "expected_pitch": 27.75,
          "real_yaw": 10.3917,
          "real_pitch": 10.4252,
          "cmd_yaw": 30.448971000000025,
          "cmd_pitch": 29.364076000000026
        },
        {
          "t": 1020,
          "expected_yaw": 28.35,
          "expected_pitch": 28.35,
          "real_yaw": 10.89889,
          "real_pitch": 10.92904,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1040,
          "expected_yaw": 28.95,
          "expected_pitch": 28.95,
          "real_yaw": 11.41747,
          "real_pitch": 11.44494,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1060,
          "expected_yaw": 29.55,
          "expected_pitch": 29.55,
          "real_yaw": 11.948780000000001,
          "real_pitch": 11.972900000000001,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1080,
          "expected_yaw": 30.150000000000002,
          "expected_pitch": 30.150000000000002,
          "real_yaw": 12.49215,
          "real_pitch": 12.512920000000001,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1100,
          "expected_yaw": 30.750000000000004,
          "expected_pitch": 30.750000000000004,
          "real_yaw": 13.04691,
          "real_pitch": 13.065000000000001,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1120,
          "expected_yaw": 31.35,
          "expected_pitch": 31.35,
          "real_yaw": 13.61373,
          "real_pitch": 13.62914,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1140,
          "expected_yaw": 31.949999999999996,
          "expected_pitch": 31.949999999999996,
          "real_yaw": 14.1906,
          "real_pitch": 14.204,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1160,
          "expected_yaw": 32.55,
          "expected_pitch": 32.55,
          "real_yaw": 14.776850000000001,
          "real_pitch": 14.78757,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1180,
          "expected_yaw": 33.150000000000006,
          "expected_pitch": 33.150000000000006,
          "real_yaw": 15.36913,
          "real_pitch": 15.37851,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1200,
          "expected_yaw": 33.75,
          "expected_pitch": 33.75,
          "real_yaw": 15.965430000000001,
          "real_pitch": 15.97414,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1220,
          "expected_yaw": 34.35,
          "expected_pitch": 34.35,
          "real_yaw": 16.56374,
          "real_pitch": 16.57178,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1240,
          "expected_yaw": 34.95,
          "expected_pitch": 34.95,
          "real_yaw": 17.16272,
          "real_pitch": 17.17076,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1260,
          "expected_yaw": 35.550000000000004,
          "expected_pitch": 35.550000000000004,
          "real_yaw": 17.76103,
          "real_pitch": 17.769740000000002,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1280,
          "expected_yaw": 36.150000000000006,
          "expected_pitch": 36.150000000000006,
          "real_yaw": 18.35934,
          "real_pitch": 18.36738,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1300,
          "expected_yaw": 36.75000000000001,
          "expected_pitch": 36.75000000000001,
          "real_yaw": 18.956310000000002,
          "real_pitch": 18.96502,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1320,
          "expected_yaw": 37.35,
          "expected_pitch": 37.35,
          "real_yaw": 19.55395,
          "real_pitch": 19.56199,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1340,
          "expected_yaw": 37.95,
          "expected_pitch": 37.95,
          "real_yaw": 20.15092,
          "real_pitch": 20.15963,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1360,
          "expected_yaw": 38.550000000000004,
          "expected_pitch": 38.550000000000004,
          "real_yaw": 20.74923,
          "real_pitch": 20.757270000000002,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1380,
          "expected_yaw": 39.15,
          "expected_pitch": 39.15,
          "real_yaw": 21.347540000000002,
          "real_pitch": 21.35558,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1400,
          "expected_yaw": 39.75,
          "expected_pitch": 39.75,
          "real_yaw": 21.94652,
          "real_pitch": 21.95456,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1420,
          "expected_yaw": 40.35,
          "expected_pitch": 40.35,
          "real_yaw": 22.54684,
          "real_pitch": 22.55421,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1440,
          "expected_yaw": 40.95,
          "expected_pitch": 40.95,
          "real_yaw": 23.14649,
          "real_pitch": 23.15453,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1460,
          "expected_yaw": 41.550000000000004,
          "expected_pitch": 41.550000000000004,
          "real_yaw": 23.74748,
          "real_pitch": 23.75485,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1480,
          "expected_yaw": 42.150000000000006,
          "expected_pitch": 42.150000000000006,
          "real_yaw": 24.3478,
          "real_pitch": 24.35517,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1500,
          "expected_yaw": 42.75,
          "expected_pitch": 42.75,
          "real_yaw": 24.94812,
          "real_pitch": 24.95549,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1520,
          "expected_yaw": 43.35,
          "expected_pitch": 43.35,
          "real_yaw": 25.54777,
          "real_pitch": 25.55581,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1540,
          "expected_yaw": 43.95,
          "expected_pitch": 43.95,
          "real_yaw": 26.14809,
          "real_pitch": 26.15546,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1560,
          "expected_yaw": 44.550000000000004,
          "expected_pitch": 44.550000000000004,
          "real_yaw": 26.74774,
          "real_pitch": 26.75578,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1580,
          "expected_yaw": 45.150000000000006,
          "expected_pitch": 45.150000000000006,
          "real_yaw": 27.34739,
          "real_pitch": 27.355430000000002,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1600,
          "expected_yaw": 45.75000000000001,
          "expected_pitch": 45.75000000000001,
          "real_yaw": 27.94704,
          "real_pitch": 27.955080000000002,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1620,
          "expected_yaw": 46.35000000000001,
          "expected_pitch": 46.35000000000001,
          "real_yaw": 28.54669,
          "real_pitch": 28.55473,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1640,
          "expected_yaw": 46.95,
          "expected_pitch": 46.95,
          "real_yaw": 29.14701,
          "real_pitch": 29.15505,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1660,
          "expected_yaw": 47.55,
          "expected_pitch": 47.55,
          "real_yaw": 29.746660000000002,
          "real_pitch": 29.7547,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1680,
          "expected_yaw": 48.13222222222222,
          "expected_pitch": 48.13222222222222,
          "real_yaw": 30.346980000000002,
          "real_pitch": 30.35502,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1700,
          "expected_yaw": 48.638888888888886,
          "expected_pitch": 48.638888888888886,
          "real_yaw": 30.947300000000002,
          "real_pitch": 30.95467,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1720,
          "expected_yaw": 49.065555555555555,
          "expected_pitch": 49.065555555555555,
          "real_yaw": 31.546950000000002,
          "real_pitch": 31.55499,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1740,
          "expected_yaw": 49.41222222222222,
          "expected_pitch": 49.41222222222222,
          "real_yaw": 32.14727,
          "real_pitch": 32.15464,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1760,
          "expected_yaw": 49.67888888888889,
          "expected_pitch": 49.67888888888889,
          "real_yaw": 32.74692,
          "real_pitch": 32.754960000000004,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1780,
          "expected_yaw": 49.86555555555556,
          "expected_pitch": 49.86555555555556,
          "real_yaw": 33.34724,
          "real_pitch": 33.35528,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1800,
          "expected_yaw": 49.97222222222222,
          "expected_pitch": 49.97222222222222,
          "real_yaw": 33.94689,
          "real_pitch": 33.954930000000004,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1820,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 34.54721,
          "real_pitch": 34.55525,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1840,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 35.146860000000004,
          "real_pitch": 35.1549,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1860,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 35.74718,
          "real_pitch": 35.75522,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1880,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 36.346830000000004,
          "real_pitch": 36.35487,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1900,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 36.94715,
          "real_pitch": 36.95519,
          "cmd_yaw": 30.19557099999996,
          "cmd_pitch": 29.244676000000016
        },
        {
          "t": 1920,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 37.546800000000005,
          "real_pitch": 37.55484,
          "cmd_yaw": 29.595570999999957,
          "cmd_pitch": 28.644676000000015
        },
        {
          "t": 1940,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 38.14712,
          "real_pitch": 38.15516,
          "cmd_yaw": 28.995570999999956,
          "cmd_pitch": 28.044676000000013
        },
        {
          "t": 1960,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 38.74677,
          "real_pitch": 38.75481,
          "cmd_yaw": 28.395570999999954,
          "cmd_pitch": 27.444676000000012
        },
        {
          "t": 1980,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 39.34709,
          "real_pitch": 39.35513,
          "cmd_yaw": 27.795570999999953,
          "cmd_pitch": 26.84467600000001
        },
        {
          "t": 2000,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 39.94674,
          "real_pitch": 39.95478,
          "cmd_yaw": 27.19557099999995,
          "cmd_pitch": 26.24467600000001
        },
        {
          "t": 2020,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 40.54505,
          "real_pitch": 40.55242,
          "cmd_yaw": 26.59557099999995,
          "cmd_pitch": 25.644676000000008
        },
        {
          "t": 2040,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 41.139340000000004,
          "real_pitch": 41.14738,
          "cmd_yaw": 25.99557099999995,
          "cmd_pitch": 25.044676000000006
        },
        {
          "t": 2060,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 41.72894,
          "real_pitch": 41.73631,
          "cmd_yaw": 25.395570999999947,
          "cmd_pitch": 24.444676000000005
        },
        {
          "t": 2080,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 42.30983,
          "real_pitch": 42.3172,
          "cmd_yaw": 24.795570999999946,
          "cmd_pitch": 23.844676000000003
        },
        {
          "t": 2100,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 42.88134,
          "real_pitch": 42.888040000000004,
          "cmd_yaw": 24.195570999999944,
          "cmd_pitch": 23.244676000000002
        },
        {
          "t": 2120,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 43.44079,
          "real_pitch": 43.44749,
          "cmd_yaw": 23.595570999999943,
          "cmd_pitch": 22.644676
        },
        {
          "t": 2140,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 43.98818,
          "real_pitch": 43.99421,
          "cmd_yaw": 22.99557099999994,
          "cmd_pitch": 22.044676
        },
        {
          "t": 2160,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 44.52284,
          "real_pitch": 44.528870000000005,
          "cmd_yaw": 22.39557099999994,
          "cmd_pitch": 21.444675999999998
        },
        {
          "t": 2180,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 45.04477,
          "real_pitch": 45.05013,
          "cmd_yaw": 21.79557099999994,
          "cmd_pitch": 20.844675999999996
        },
        {
          "t": 2200,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 45.55464,
          "real_pitch": 45.56,
          "cmd_yaw": 21.195570999999937,
          "cmd_pitch": 20.244675999999995
        },
        {
          "t": 2220,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 46.05245,
          "real_pitch": 46.05781,
          "cmd_yaw": 20.595570999999936,
          "cmd_pitch": 19.644675999999993
        },
        {
          "t": 2240,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 46.53954,
          "real_pitch": 46.54423,
          "cmd_yaw": 19.995570999999934,
          "cmd_pitch": 19.044675999999992
        },
        {
          "t": 2260,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 47.01457,
          "real_pitch": 47.01926,
          "cmd_yaw": 19.395570999999933,
          "cmd_pitch": 18.44467599999999
        },
        {
          "t": 2280,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 47.478880000000004,
          "real_pitch": 47.4829,
          "cmd_yaw": 18.79557099999993,
          "cmd_pitch": 17.84467599999999
        },
        {
          "t": 2300,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 47.93113,
          "real_pitch": 47.93515,
          "cmd_yaw": 18.19557099999993,
          "cmd_pitch": 17.244675999999988
        },
        {
          "t": 2320,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 48.371990000000004,
          "real_pitch": 48.37601,
          "cmd_yaw": 17.59557099999993,
          "cmd_pitch": 16.644675999999986
        },
        {
          "t": 2340,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 48.80146,
          "real_pitch": 48.80481,
          "cmd_yaw": 16.995570999999927,
          "cmd_pitch": 16.044675999999985
        },
        {
          "t": 2360,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 49.2182,
          "real_pitch": 49.22155,
          "cmd_yaw": 16.39557099999993,
          "cmd_pitch": 15.444675999999983
        },
        {
          "t": 2380,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 49.62355,
          "real_pitch": 49.62623,
          "cmd_yaw": 15.79557099999993,
          "cmd_pitch": 14.844675999999984
        },
        {
          "t": 2400,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.01617,
          "real_pitch": 50.01885,
          "cmd_yaw": 15.19557099999993,
          "cmd_pitch": 14.244675999999984
        },
        {
          "t": 2420,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.396730000000005,
          "real_pitch": 50.398740000000004,
          "cmd_yaw": 14.59557099999993,
          "cmd_pitch": 13.644675999999984
        },
        {
          "t": 2440,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.76523,
          "real_pitch": 50.76724,
          "cmd_yaw": 13.99557099999993,
          "cmd_pitch": 13.044675999999985
        },
        {
          "t": 2460,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 51.12234,
          "real_pitch": 51.12301,
          "cmd_yaw": 13.395570999999931,
          "cmd_pitch": 12.444675999999985
        },
        {
          "t": 2480,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 51.46672,
          "real_pitch": 51.46739,
          "cmd_yaw": 12.795570999999931,
          "cmd_pitch": 11.844675999999986
        },
        {
          "t": 2500,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 51.799040000000005,
          "real_pitch": 51.799710000000005,
          "cmd_yaw": 12.195570999999932,
          "cmd_pitch": 11.244675999999986
        },
        {
          "t": 2520,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 52.11997,
          "real_pitch": 52.11997,
          "cmd_yaw": 11.595570999999932,
          "cmd_pitch": 10.644675999999986
        },
        {
          "t": 2540,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 52.42884,
          "real_pitch": 52.42884,
          "cmd_yaw": 10.995570999999932,
          "cmd_pitch": 10.044675999999987
        },
        {
          "t": 2560,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 52.72565,
          "real_pitch": 52.72498,
          "cmd_yaw": 10.395570999999933,
          "cmd_pitch": 9.444675999999987
        },
        {
          "t": 2580,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 53.010400000000004,
          "real_pitch": 53.009730000000005,
          "cmd_yaw": 9.795570999999933,
          "cmd_pitch": 8.844675999999987
        },
        {
          "t": 2600,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 53.28309,
          "real_pitch": 53.28175,
          "cmd_yaw": 9.195570999999934,
          "cmd_pitch": 8.244675999999988
        },
        {
          "t": 2620,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 53.54372,
          "real_pitch": 53.54238,
          "cmd_yaw": 8.595570999999934,
          "cmd_pitch": 7.644675999999988
        },
        {
          "t": 2640,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 53.79229,
          "real_pitch": 53.79095,
          "cmd_yaw": 7.995570999999934,
          "cmd_pitch": 7.044675999999988
        },
        {
          "t": 2660,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 54.02947,
          "real_pitch": 54.027460000000005,
          "cmd_yaw": 7.395570999999935,
          "cmd_pitch": 6.444675999999989
        },
        {
          "t": 2680,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 54.25392,
          "real_pitch": 54.25191,
          "cmd_yaw": 6.795570999999935,
          "cmd_pitch": 5.844675999999989
        },
        {
          "t": 2700,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 54.46698,
          "real_pitch": 54.4643,
          "cmd_yaw": 6.195570999999935,
          "cmd_pitch": 5.2446759999999895
        },
        {
          "t": 2720,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 54.66731,
          "real_pitch": 54.66463,
          "cmd_yaw": 5.595570999999936,
          "cmd_pitch": 4.64467599999999
        },
        {
          "t": 2740,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 54.85625,
          "real_pitch": 54.852900000000005,
          "cmd_yaw": 4.995570999999936,
          "cmd_pitch": 4.04467599999999
        },
        {
          "t": 2760,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 55.03313,
          "real_pitch": 55.02911,
          "cmd_yaw": 4.3955709999999355,
          "cmd_pitch": 3.44467599999999
        },
        {
          "t": 2780,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 55.19795,
          "real_pitch": 55.19393,
          "cmd_yaw": 3.7955709999999354,
          "cmd_pitch": 2.84467599999999
        },
        {
          "t": 2800,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 55.35071,
          "real_pitch": 55.34602,
          "cmd_yaw": 3.1955709999999353,
          "cmd_pitch": 2.24467599999999
        },
        {
          "t": 2820,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 55.49141,
          "real_pitch": 55.486720000000005,
          "cmd_yaw": 2.5955709999999352,
          "cmd_pitch": 1.6446759999999898
        },
        {
          "t": 2840,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 55.62005,
          "real_pitch": 55.61536,
          "cmd_yaw": 1.9955709999999351,
          "cmd_pitch": 1.0446759999999897
        },
        {
          "t": 2860,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 55.736630000000005,
          "real_pitch": 55.73127,
          "cmd_yaw": 1.3955709999999353,
          "cmd_pitch": 0.4446759999999898
        },
        {
          "t": 2880,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 55.84115,
          "real_pitch": 55.83579,
          "cmd_yaw": 0.7955709999999353,
          "cmd_pitch": -0.15532400000001018
        },
        {
          "t": 2900,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 55.93428,
          "real_pitch": 55.92825,
          "cmd_yaw": 0.19557099999993532,
          "cmd_pitch": -0.7553240000000101
        },
        {
          "t": 2920,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 56.01468,
          "real_pitch": 56.00865,
          "cmd_yaw": -0.40442900000006465,
          "cmd_pitch": -1.3553240000000102
        },
        {
          "t": 2940,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 56.083690000000004,
          "real_pitch": 56.07699,
          "cmd_yaw": -1.0044290000000649,
          "cmd_pitch": -1.9553240000000103
        },
        {
          "t": 2960,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 56.140640000000005,
          "real_pitch": 56.13327,
          "cmd_yaw": -1.604429000000065,
          "cmd_pitch": -2.5553240000000104
        },
        {
          "t": 2980,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 56.18486,
          "real_pitch": 56.178160000000005,
          "cmd_yaw": -2.204429000000065,
          "cmd_pitch": -3.1553240000000105
        },
        {
          "t": 3000,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 56.217690000000005,
          "real_pitch": 56.21032,
          "cmd_yaw": -2.804429000000065,
          "cmd_pitch": -3.7553240000000105
        },
        {
          "t": 3020,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 56.23846,
          "real_pitch": 56.23109,
          "cmd_yaw": -3.4044290000000648,
          "cmd_pitch": -4.35532400000001
        },
        {
          "t": 3040,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 56.247170000000004,
          "real_pitch": 56.23913,
          "cmd_yaw": -4.004429000000064,
          "cmd_pitch": -4.95532400000001
        },
        {
          "t": 3060,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 56.24382,
          "real_pitch": 56.235780000000005,
          "cmd_yaw": -4.604429000000064,
          "cmd_pitch": -5.5553240000000095
        },
        {
          "t": 3080,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 56.22908,
          "real_pitch": 56.22037,
          "cmd_yaw": -5.204429000000063,
          "cmd_pitch": -6.155324000000009
        },
        {
          "t": 3100,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 56.20161,
          "real_pitch": 56.19223,
          "cmd_yaw": -5.804429000000063,
          "cmd_pitch": -6.755324000000009
        },
        {
          "t": 3120,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 56.16208,
          "real_pitch": 56.1527,
          "cmd_yaw": -6.4044290000000625,
          "cmd_pitch": -7.355324000000008
        },
        {
          "t": 3140,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 56.111160000000005,
          "real_pitch": 56.10111,
          "cmd_yaw": -7.004429000000062,
          "cmd_pitch": -7.955324000000008
        },
        {
          "t": 3160,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 56.04751,
          "real_pitch": 56.03813,
          "cmd_yaw": -7.604429000000062,
          "cmd_pitch": -8.555324000000008
        },
        {
          "t": 3180,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 55.97247,
          "real_pitch": 55.96242,
          "cmd_yaw": -8.204429000000061,
          "cmd_pitch": -9.155324000000007
        },
        {
          "t": 3200,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 55.88537,
          "real_pitch": 55.87465,
          "cmd_yaw": -8.804429000000061,
          "cmd_pitch": -9.755324000000007
        },
        {
          "t": 3220,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 55.786210000000004,
          "real_pitch": 55.774820000000005,
          "cmd_yaw": -9.40442900000006,
          "cmd_pitch": -10.355324000000007
        },
        {
          "t": 3240,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 55.67499,
          "real_pitch": 55.6636,
          "cmd_yaw": -10.00442900000006,
          "cmd_pitch": -10.955324000000006
        },
        {
          "t": 3260,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 55.55171,
          "real_pitch": 55.53965,
          "cmd_yaw": -10.055528999999984,
          "cmd_pitch": -10.967563999999987
        },
        {
          "t": 3280,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 55.41637,
          "real_pitch": 55.40431,
          "cmd_yaw": -9.736608999999993,
          "cmd_pitch": -10.643284
        },
        {
          "t": 3300,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 55.26897,
          "real_pitch": 55.256910000000005,
          "cmd_yaw": -9.393569000000005,
          "cmd_pitch": -10.304264000000009
        },
        {
          "t": 3320,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 55.10951,
          "real_pitch": 55.09745,
          "cmd_yaw": -9.02640900000002,
          "cmd_pitch": -9.937104000000025
        },
        {
          "t": 3340,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 54.93866,
          "real_pitch": 54.92593,
          "cmd_yaw": -8.635128999999983,
          "cmd_pitch": -9.545823999999987
        },
        {
          "t": 3360,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 54.75575,
          "real_pitch": 54.74235,
          "cmd_yaw": -8.225088999999988,
          "cmd_pitch": -9.130423999999996
        },
        {
          "t": 3380,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 54.56279,
          "real_pitch": 54.54939,
          "cmd_yaw": -7.786909,
          "cmd_pitch": -8.690904000000009
        },
        {
          "t": 3400,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 54.363130000000005,
          "real_pitch": 54.34973,
          "cmd_yaw": -7.340689000000003,
          "cmd_pitch": -8.248704000000009
        },
        {
          "t": 3420,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 54.15945,
          "real_pitch": 54.14605,
          "cmd_yaw": -6.901169000000044,
          "cmd_pitch": -7.809183999999993
        },
        {
          "t": 3440,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 53.95577,
          "real_pitch": 53.942370000000004,
          "cmd_yaw": -6.469688999999965,
          "cmd_pitch": -7.377704000000014
        },
        {
          "t": 3460,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 53.75544,
          "real_pitch": 53.74271,
          "cmd_yaw": -6.062329000000011,
          "cmd_pitch": -6.970344000000017
        },
        {
          "t": 3480,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 53.56181,
          "real_pitch": 53.549080000000004,
          "cmd_yaw": -5.681768999999994,
          "cmd_pitch": -6.595143999999996
        },
        {
          "t": 3500,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 53.375550000000004,
          "real_pitch": 53.36416,
          "cmd_yaw": -5.334709000000009,
          "cmd_pitch": -6.244064000000014
        },
        {
          "t": 3520,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 53.19867,
          "real_pitch": 53.18795,
          "cmd_yaw": -5.0064090000000245,
          "cmd_pitch": -5.926483999999965
        },
        {
          "t": 3540,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 53.03117,
          "real_pitch": 53.020450000000004,
          "cmd_yaw": -4.708928999999975,
          "cmd_pitch": -5.626324000000016
        },
        {
          "t": 3560,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 52.87238,
          "real_pitch": 52.86233,
          "cmd_yaw": -4.4302090000000245,
          "cmd_pitch": -5.3435840000000265
        },
        {
          "t": 3580,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 52.722300000000004,
          "real_pitch": 52.712920000000004,
          "cmd_yaw": -4.164888999999979,
          "cmd_pitch": -5.083623999999977
        },
        {
          "t": 3600,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 52.57959,
          "real_pitch": 52.57088,
          "cmd_yaw": -3.916989000000035,
          "cmd_pitch": -4.837064000000032
        },
        {
          "t": 3620,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 52.444250000000004,
          "real_pitch": 52.43554,
          "cmd_yaw": -3.6757890000000004,
          "cmd_pitch": -4.597203999999996
        },
        {
          "t": 3640,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 52.31561,
          "real_pitch": 52.30757,
          "cmd_yaw": -3.4493290000000116,
          "cmd_pitch": -4.36672400000001
        },
        {
          "t": 3660,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 52.193000000000005,
          "real_pitch": 52.18563,
          "cmd_yaw": -3.2322489999999733,
          "cmd_pitch": -4.155003999999968
        },
        {
          "t": 3680,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 52.07709,
          "real_pitch": 52.069720000000004,
          "cmd_yaw": -3.0232090000000427,
          "cmd_pitch": -3.9473040000000363
        },
        {
          "t": 3700,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 51.96654,
          "real_pitch": 51.95917,
          "cmd_yaw": -2.831588999999957,
          "cmd_pitch": -3.7516640000000105
        },
        {
          "t": 3720,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 51.86135,
          "real_pitch": 51.85465,
          "cmd_yaw": -2.642649000000026,
          "cmd_pitch": -3.56272399999998
        },
        {
          "t": 3740,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 51.761520000000004,
          "real_pitch": 51.75549,
          "cmd_yaw": -2.4644290000000013,
          "cmd_pitch": -3.389863999999994
        },
        {
          "t": 3760,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 51.66772,
          "real_pitch": 51.66169,
          "cmd_yaw": -2.2969290000000258,
          "cmd_pitch": -3.2237040000000174
        },
        {
          "t": 3780,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 51.578610000000005,
          "real_pitch": 51.57325,
          "cmd_yaw": -2.1455089999999957,
          "cmd_pitch": -3.0682639999999903
        },
        {
          "t": 3800,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 51.49419,
          "real_pitch": 51.48883,
          "cmd_yaw": -1.9954290000000214,
          "cmd_pitch": -2.923544000000012
        },
        {
          "t": 3820,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 51.41446,
          "real_pitch": 51.40977,
          "cmd_yaw": -1.8547289999999976,
          "cmd_pitch": -2.7788239999999913
        },
        {
          "t": 3840,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 51.338750000000005,
          "real_pitch": 51.33406,
          "cmd_yaw": -1.7234089999999669,
          "cmd_pitch": -2.6528640000000134
        },
        {
          "t": 3860,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 51.26706,
          "real_pitch": 51.263040000000004,
          "cmd_yaw": -1.5961090000000469,
          "cmd_pitch": -2.521543999999997
        },
        {
          "t": 3880,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 51.19939,
          "real_pitch": 51.195370000000004,
          "cmd_yaw": -1.4768489999999788,
          "cmd_pitch": -2.4076440000000243
        },
        {
          "t": 3900,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 51.13574,
          "real_pitch": 51.13172,
          "cmd_yaw": -1.3656290000000042,
          "cmd_pitch": -2.29240400000001
        },
        {
          "t": 3920,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 51.07477,
          "real_pitch": 51.07142,
          "cmd_yaw": -1.262448999999981,
          "cmd_pitch": -2.189223999999987
        },
        {
          "t": 3940,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 51.01782,
          "real_pitch": 51.0138,
          "cmd_yaw": -1.1565890000000167,
          "cmd_pitch": -2.0887240000000187
        },
        {
          "t": 3960,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.96288,
          "real_pitch": 50.9602,
          "cmd_yaw": -1.066808999999998,
          "cmd_pitch": -1.9895640000000068
        },
        {
          "t": 3980,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.91196,
          "real_pitch": 50.90861,
          "cmd_yaw": -0.9689889999999849,
          "cmd_pitch": -1.906483999999983
        },
        {
          "t": 4000,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.86305,
          "real_pitch": 50.859700000000004,
          "cmd_yaw": -0.891269000000014,
          "cmd_pitch": -1.815364000000022
        },
        {
          "t": 4020,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.81682,
          "real_pitch": 50.81414,
          "cmd_yaw": -0.8055090000000064,
          "cmd_pitch": -1.7336240000000114
        },
        {
          "t": 4040,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.773270000000004,
          "real_pitch": 50.77059,
          "cmd_yaw": -0.7291289999999918,
          "cmd_pitch": -1.6626039999999929
        },
        {
          "t": 4060,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.73173,
          "real_pitch": 50.72905,
          "cmd_yaw": -0.6581090000000301,
          "cmd_pitch": -1.5875639999999773
        },
        {
          "t": 4080,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.69287,
          "real_pitch": 50.69019,
          "cmd_yaw": -0.587088999999969,
          "cmd_pitch": -1.5165440000000157
        },
        {
          "t": 4100,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.656020000000005,
          "real_pitch": 50.65334,
          "cmd_yaw": -0.5254490000000004,
          "cmd_pitch": -1.4549040000000044
        },
        {
          "t": 4120,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.62051,
          "real_pitch": 50.618500000000004,
          "cmd_yaw": -0.463809000000046,
          "cmd_pitch": -1.3932639999999932
        },
        {
          "t": 4140,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.58768,
          "real_pitch": 50.58567,
          "cmd_yaw": -0.4008289999999931,
          "cmd_pitch": -1.3356440000000358
        },
        {
          "t": 4160,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.55619,
          "real_pitch": 50.55418,
          "cmd_yaw": -0.35124899999997294,
          "cmd_pitch": -1.282043999999976
        },
        {
          "t": 4180,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.52671,
          "real_pitch": 50.5247,
          "cmd_yaw": -0.2963090000000136,
          "cmd_pitch": -1.2271040000000166
        },
        {
          "t": 4200,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.49857,
          "real_pitch": 50.49656,
          "cmd_yaw": -0.24940900000000565,
          "cmd_pitch": -1.1802040000000087
        },
        {
          "t": 4220,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.47177,
          "real_pitch": 50.46976,
          "cmd_yaw": -0.2011689999999987,
          "cmd_pitch": -1.1319640000000017
        },
        {
          "t": 4240,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.446310000000004,
          "real_pitch": 50.444970000000005,
          "cmd_yaw": -0.15560899999998978,
          "cmd_pitch": -1.0864039999999928
        },
        {
          "t": 4260,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.42286,
          "real_pitch": 50.42085,
          "cmd_yaw": -0.11272900000003572,
          "cmd_pitch": -1.0488840000000348
        },
        {
          "t": 4280,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.40008,
          "real_pitch": 50.398740000000004,
          "cmd_yaw": -0.07788899999997623,
          "cmd_pitch": -1.0046639999999822
        },
        {
          "t": 4300,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.378640000000004,
          "real_pitch": 50.3773,
          "cmd_yaw": -0.03634900000002117,
          "cmd_pitch": -0.9725040000000202
        },
        {
          "t": 4320,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.358540000000005,
          "real_pitch": 50.3572,
          "cmd_yaw": -0.0015090000000185233,
          "cmd_pitch": -0.9336439999999637
        },
        {
          "t": 4340,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.339110000000005,
          "real_pitch": 50.33777,
          "cmd_yaw": 0.030650999999986106,
          "cmd_pitch": -0.9014840000000017
        },
        {
          "t": 4360,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.321020000000004,
          "real_pitch": 50.31968,
          "cmd_yaw": 0.06549099999998875,
          "cmd_pitch": -0.8666439999999991
        },
        {
          "t": 4380,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.3036,
          "real_pitch": 50.30293,
          "cmd_yaw": 0.09363099999999636,
          "cmd_pitch": -0.8385039999999915
        },
        {
          "t": 4400,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.28752,
          "real_pitch": 50.28685,
          "cmd_yaw": 0.12445100000000198,
          "cmd_pitch": -0.8130440000000387
        },
        {
          "t": 4420,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.272110000000005,
          "real_pitch": 50.27144,
          "cmd_yaw": 0.14857100000001255,
          "cmd_pitch": -0.7849039999999885
        },
        {
          "t": 4440,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.25737,
          "real_pitch": 50.2567,
          "cmd_yaw": 0.1753709999999643,
          "cmd_pitch": -0.7581039999999799
        },
        {
          "t": 4460,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.243970000000004,
          "real_pitch": 50.243300000000005,
          "cmd_yaw": 0.20083100000001652,
          "cmd_pitch": -0.7326440000000272
        },
        {
          "t": 4480,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.23057,
          "real_pitch": 50.2299,
          "cmd_yaw": 0.21959099999997422,
          "cmd_pitch": -0.7138840000000268
        },
        {
          "t": 4500,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.21851,
          "real_pitch": 50.21784,
          "cmd_yaw": 0.24639100000002545,
          "cmd_pitch": -0.6870839999999756
        },
        {
          "t": 4520,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.20712,
          "real_pitch": 50.206450000000004,
          "cmd_yaw": 0.26247099999998513,
          "cmd_pitch": -0.6710040000000159
        },
        {
          "t": 4540,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.195730000000005,
          "real_pitch": 50.195060000000005,
          "cmd_yaw": 0.28123099999998546,
          "cmd_pitch": -0.6522440000000156
        },
        {
          "t": 4560,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.18501,
          "real_pitch": 50.18501,
          "cmd_yaw": 0.3040109999999828,
          "cmd_pitch": -0.6294640000000182
        },
        {
          "t": 4580,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.17563,
          "real_pitch": 50.17496,
          "cmd_yaw": 0.321431000000041,
          "cmd_pitch": -0.6174039999999561
        },
        {
          "t": 4600,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.166250000000005,
          "real_pitch": 50.16558,
          "cmd_yaw": 0.33215100000000464,
          "cmd_pitch": -0.5973039999999994
        },
        {
          "t": 4620,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.156870000000005,
          "real_pitch": 50.156870000000005,
          "cmd_yaw": 0.3509109999999481,
          "cmd_pitch": -0.5825639999999961
        },
        {
          "t": 4640,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.148830000000004,
          "real_pitch": 50.148160000000004,
          "cmd_yaw": 0.3696709999999911,
          "cmd_pitch": -0.5691640000000486
        },
        {
          "t": 4660,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.14079,
          "real_pitch": 50.14012,
          "cmd_yaw": 0.37771099999999935,
          "cmd_pitch": -0.5517440000000047
        },
        {
          "t": 4680,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.13342,
          "real_pitch": 50.13275,
          "cmd_yaw": 0.39379100000000167,
          "cmd_pitch": -0.5396839999999994
        },
        {
          "t": 4700,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.12605,
          "real_pitch": 50.12605,
          "cmd_yaw": 0.40451100000000795,
          "cmd_pitch": -0.5289639999999931
        },
        {
          "t": 4720,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.119350000000004,
          "real_pitch": 50.119350000000004,
          "cmd_yaw": 0.41925100000001125,
          "cmd_pitch": -0.5195839999999858
        },
        {
          "t": 4740,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.11332,
          "real_pitch": 50.11265,
          "cmd_yaw": 0.4286309999999617,
          "cmd_pitch": -0.5061840000000384
        },
        {
          "t": 4760,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.10729,
          "real_pitch": 50.10662,
          "cmd_yaw": 0.4366710000000126,
          "cmd_pitch": -0.4927839999999914
        },
        {
          "t": 4780,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.10126,
          "real_pitch": 50.10126,
          "cmd_yaw": 0.44873100000001787,
          "cmd_pitch": -0.48474399999998313
        },
        {
          "t": 4800,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.0959,
          "real_pitch": 50.0959,
          "cmd_yaw": 0.4607909999999663,
          "cmd_pitch": -0.4780440000000307
        },
        {
          "t": 4820,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.090540000000004,
          "real_pitch": 50.090540000000004,
          "cmd_yaw": 0.4674910000000182,
          "cmd_pitch": -0.4673239999999818
        },
        {
          "t": 4840,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.08585,
          "real_pitch": 50.08585,
          "cmd_yaw": 0.47821099999996763,
          "cmd_pitch": -0.4566040000000324
        },
        {
          "t": 4860,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.081160000000004,
          "real_pitch": 50.081160000000004,
          "cmd_yaw": 0.4835710000000205,
          "cmd_pitch": -0.4512439999999795
        },
        {
          "t": 4880,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.07714,
          "real_pitch": 50.07647,
          "cmd_yaw": 0.49295099999997094,
          "cmd_pitch": -0.44186400000002907
        },
        {
          "t": 4900,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.07312,
          "real_pitch": 50.07245,
          "cmd_yaw": 0.4969710000000248,
          "cmd_pitch": -0.43248399999997916
        },
        {
          "t": 4920,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.0691,
          "real_pitch": 50.06843,
          "cmd_yaw": 0.5050109999999762,
          "cmd_pitch": -0.42846400000002477
        },
        {
          "t": 4940,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.06508,
          "real_pitch": 50.06508,
          "cmd_yaw": 0.5130510000000271,
          "cmd_pitch": -0.4204239999999739
        },
        {
          "t": 4960,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.061730000000004,
          "real_pitch": 50.061730000000004,
          "cmd_yaw": 0.5210909999999785,
          "cmd_pitch": -0.4177440000000185
        },
        {
          "t": 4980,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.05838,
          "real_pitch": 50.05838,
          "cmd_yaw": 0.5237709999999766,
          "cmd_pitch": -0.41104400000002345
        },
        {
          "t": 5000,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.05503,
          "real_pitch": 50.05503,
          "cmd_yaw": 0.5304710000000284,
          "cmd_pitch": -0.40434399999997156
        },
        {
          "t": 5020,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.052350000000004,
          "real_pitch": 50.052350000000004,
          "cmd_yaw": 0.5371709999999809,
          "cmd_pitch": -0.39764400000001915
        },
        {
          "t": 5040,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.04967,
          "real_pitch": 50.04967,
          "cmd_yaw": 0.5385109999999799,
          "cmd_pitch": -0.39630400000002014
        },
        {
          "t": 5060,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.04699,
          "real_pitch": 50.04699,
          "cmd_yaw": 0.5438710000000327,
          "cmd_pitch": -0.39094399999996726
        },
        {
          "t": 5080,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.04431,
          "real_pitch": 50.04431,
          "cmd_yaw": 0.5492309999999861,
          "cmd_pitch": -0.38558400000001386
        },
        {
          "t": 5100,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.042300000000004,
          "real_pitch": 50.041630000000005,
          "cmd_yaw": 0.5545909999999822,
          "cmd_pitch": -0.3802240000000178
        },
        {
          "t": 5120,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.03962,
          "real_pitch": 50.03962,
          "cmd_yaw": 0.5545909999999822,
          "cmd_pitch": -0.3748640000000218
        },
        {
          "t": 5140,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.03761,
          "real_pitch": 50.03761,
          "cmd_yaw": 0.5639710000000321,
          "cmd_pitch": -0.37486399999996495
        },
        {
          "t": 5160,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.0356,
          "real_pitch": 50.0356,
          "cmd_yaw": 0.5639709999999895,
          "cmd_pitch": -0.37084400000001055
        },
        {
          "t": 5180,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.033590000000004,
          "real_pitch": 50.033590000000004,
          "cmd_yaw": 0.5679909999999865,
          "cmd_pitch": -0.36682400000001353
        },
        {
          "t": 5200,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.032250000000005,
          "real_pitch": 50.03158,
          "cmd_yaw": 0.5720109999999835,
          "cmd_pitch": -0.3628040000000165
        },
        {
          "t": 5220,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.03024,
          "real_pitch": 50.03024,
          "cmd_yaw": 0.5706709999999845,
          "cmd_pitch": -0.35878399999996263
        },
        {
          "t": 5240,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.0289,
          "real_pitch": 50.02823,
          "cmd_yaw": 0.5787110000000354,
          "cmd_pitch": -0.3601240000000043
        },
        {
          "t": 5260,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.02689,
          "real_pitch": 50.02689,
          "cmd_yaw": 0.5773709999999938,
          "cmd_pitch": -0.3520840000000102
        },
        {
          "t": 5280,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.02555,
          "real_pitch": 50.02555,
          "cmd_yaw": 0.5854109999999878,
          "cmd_pitch": -0.35342400000000923
        },
        {
          "t": 5300,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.024210000000004,
          "real_pitch": 50.024210000000004,
          "cmd_yaw": 0.5840709999999888,
          "cmd_pitch": -0.3507440000000112
        },
        {
          "t": 5320,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.022870000000005,
          "real_pitch": 50.022870000000005,
          "cmd_yaw": 0.5867509999999868,
          "cmd_pitch": -0.3480640000000132
        },
        {
          "t": 5340,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.02153,
          "real_pitch": 50.02153,
          "cmd_yaw": 0.5894309999999848,
          "cmd_pitch": -0.3453840000000152
        },
        {
          "t": 5360,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.02086,
          "real_pitch": 50.02019,
          "cmd_yaw": 0.5921110000000397,
          "cmd_pitch": -0.3427039999999603
        },
        {
          "t": 5380,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.01952,
          "real_pitch": 50.01952,
          "cmd_yaw": 0.589430999999999,
          "cmd_pitch": -0.34002400000000493
        },
        {
          "t": 5400,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.01818,
          "real_pitch": 50.01818,
          "cmd_yaw": 0.5961309999999941,
          "cmd_pitch": -0.34270400000000295
        },
        {
          "t": 5420,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.01751,
          "real_pitch": 50.01751,
          "cmd_yaw": 0.5988109999999921,
          "cmd_pitch": -0.3360040000000079
        },
        {
          "t": 5440,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.01684,
          "real_pitch": 50.01617,
          "cmd_yaw": 0.5961309999999941,
          "cmd_pitch": -0.3386840000000059
        },
        {
          "t": 5460,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.0155,
          "real_pitch": 50.0155,
          "cmd_yaw": 0.5974709999999931,
          "cmd_pitch": -0.3319840000000109
        },
        {
          "t": 5480,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.01483,
          "real_pitch": 50.01483,
          "cmd_yaw": 0.6041709999999881,
          "cmd_pitch": -0.3346640000000089
        },
        {
          "t": 5500,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.014160000000004,
          "real_pitch": 50.014160000000004,
          "cmd_yaw": 0.6014909999999901,
          "cmd_pitch": -0.3333240000000099
        },
        {
          "t": 5520,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.013490000000004,
          "real_pitch": 50.013490000000004,
          "cmd_yaw": 0.6028309999999891,
          "cmd_pitch": -0.3319840000000109
        },
        {
          "t": 5540,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.012820000000005,
          "real_pitch": 50.012820000000005,
          "cmd_yaw": 0.6041709999999881,
          "cmd_pitch": -0.3306440000000119
        },
        {
          "t": 5560,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.01215,
          "real_pitch": 50.01215,
          "cmd_yaw": 0.6055109999999871,
          "cmd_pitch": -0.32930400000001286
        },
        {
          "t": 5580,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.01148,
          "real_pitch": 50.01148,
          "cmd_yaw": 0.606851000000043,
          "cmd_pitch": -0.327963999999957
        },
        {
          "t": 5600,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.01081,
          "real_pitch": 50.01081,
          "cmd_yaw": 0.6081909999999994,
          "cmd_pitch": -0.32662400000000064
        },
        {
          "t": 5620,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.01014,
          "real_pitch": 50.01014,
          "cmd_yaw": 0.6095309999999984,
          "cmd_pitch": -0.3252840000000016
        },
        {
          "t": 5640,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00947,
          "real_pitch": 50.00947,
          "cmd_yaw": 0.6108709999999974,
          "cmd_pitch": -0.3239440000000026
        },
        {
          "t": 5660,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.0088,
          "real_pitch": 50.0088,
          "cmd_yaw": 0.6122109999999964,
          "cmd_pitch": -0.3226040000000036
        },
        {
          "t": 5680,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.0088,
          "real_pitch": 50.0088,
          "cmd_yaw": 0.6135509999999954,
          "cmd_pitch": -0.3212640000000046
        },
        {
          "t": 5700,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00813,
          "real_pitch": 50.00813,
          "cmd_yaw": 0.6095309999999984,
          "cmd_pitch": -0.3252840000000016
        },
        {
          "t": 5720,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00746,
          "real_pitch": 50.00746,
          "cmd_yaw": 0.6148909999999944,
          "cmd_pitch": -0.3199240000000056
        },
        {
          "t": 5740,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00746,
          "real_pitch": 50.00746,
          "cmd_yaw": 0.6162309999999934,
          "cmd_pitch": -0.3185840000000066
        },
        {
          "t": 5760,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00679,
          "real_pitch": 50.00679,
          "cmd_yaw": 0.6122109999999964,
          "cmd_pitch": -0.3226040000000036
        },
        {
          "t": 5780,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00679,
          "real_pitch": 50.00612,
          "cmd_yaw": 0.6175709999999924,
          "cmd_pitch": -0.3172440000000076
        },
        {
          "t": 5800,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00612,
          "real_pitch": 50.00612,
          "cmd_yaw": 0.6135509999999954,
          "cmd_pitch": -0.31590400000000857
        },
        {
          "t": 5820,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00612,
          "real_pitch": 50.00545,
          "cmd_yaw": 0.6189109999999914,
          "cmd_pitch": -0.3199240000000056
        },
        {
          "t": 5840,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00545,
          "real_pitch": 50.00545,
          "cmd_yaw": 0.6148909999999944,
          "cmd_pitch": -0.31456400000000956
        },
        {
          "t": 5860,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00545,
          "real_pitch": 50.00545,
          "cmd_yaw": 0.6202509999999904,
          "cmd_pitch": -0.3185840000000066
        },
        {
          "t": 5880,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.004780000000004,
          "real_pitch": 50.004780000000004,
          "cmd_yaw": 0.6162309999999934,
          "cmd_pitch": -0.3185840000000066
        },
        {
          "t": 5900,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.004780000000004,
          "real_pitch": 50.004780000000004,
          "cmd_yaw": 0.6215909999999895,
          "cmd_pitch": -0.31322400000001055
        },
        {
          "t": 5920,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.004110000000004,
          "real_pitch": 50.004110000000004,
          "cmd_yaw": 0.6175709999999924,
          "cmd_pitch": -0.3172440000000076
        },
        {
          "t": 5940,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.004110000000004,
          "real_pitch": 50.004110000000004,
          "cmd_yaw": 0.6229309999999885,
          "cmd_pitch": -0.31188400000001154
        },
        {
          "t": 5960,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.004110000000004,
          "real_pitch": 50.004110000000004,
          "cmd_yaw": 0.6189109999999914,
          "cmd_pitch": -0.31590400000000857
        },
        {
          "t": 5980,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.003440000000005,
          "real_pitch": 50.003440000000005,
          "cmd_yaw": 0.6189109999999914,
          "cmd_pitch": -0.31590400000000857
        },
        {
          "t": 6000,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.003440000000005,
          "real_pitch": 50.003440000000005,
          "cmd_yaw": 0.6242709999999875,
          "cmd_pitch": -0.31054400000001253
        }
      ]
    },
    {
      "id": "d80_diag_current",
      "name": "80° диагональ · текущий ff",
      "cfg": {
        "stepDeg": 80,
        "diagonal": true,
        "controlLaw": "ff",
        "durationMs": 6000
      },
      "notes": "Текущий закон (production-совместимый ff), калиброванные константы.",
      "metrics": {
        "overshootX": 6.23972,
        "overshootZ": 6.24776,
        "finalErrX": -0.05495,
        "finalErrZ": -0.05562,
        "cmdFlip": 3,
        "TV": 162.4834,
        "maxDeviationFromLine": 0.106596,
        "deviationAtMs": 200,
        "numberOfZSignChanges": 2,
        "settleMs": 5500,
        "T_phys": 2997.666667
      },
      "theory": {
        "T_min": 2997.666667,
        "T_move": 2816.666667,
        "deadTimeMs": 181,
        "regime": "trapezoid",
        "a_eff": 200,
        "platform": "rk3588_mali"
      },
      "samples": [
        {
          "t": 0,
          "expected_yaw": 0,
          "expected_pitch": 0,
          "real_yaw": -0.01273,
          "real_pitch": 0.006030000000000001,
          "cmd_yaw": 0.627131,
          "cmd_pitch": -0.307684
        },
        {
          "t": 20,
          "expected_yaw": 0.04,
          "expected_pitch": 0.04,
          "real_yaw": -0.02479,
          "real_pitch": 0.012060000000000001,
          "cmd_yaw": 1.0489709999999999,
          "cmd_pitch": -0.03592400000000001
        },
        {
          "t": 40,
          "expected_yaw": 0.16,
          "expected_pitch": 0.16,
          "real_yaw": -0.03752,
          "real_pitch": 0.01876,
          "cmd_yaw": 1.648971,
          "cmd_pitch": 0.564076
        },
        {
          "t": 60,
          "expected_yaw": 0.36,
          "expected_pitch": 0.36,
          "real_yaw": -0.05025,
          "real_pitch": 0.02479,
          "cmd_yaw": 2.248971,
          "cmd_pitch": 1.1640759999999999
        },
        {
          "t": 80,
          "expected_yaw": 0.64,
          "expected_pitch": 0.64,
          "real_yaw": -0.06298000000000001,
          "real_pitch": 0.03082,
          "cmd_yaw": 2.848971,
          "cmd_pitch": 1.7640759999999998
        },
        {
          "t": 100,
          "expected_yaw": 1,
          "expected_pitch": 1,
          "real_yaw": -0.07437,
          "real_pitch": 0.03685,
          "cmd_yaw": 3.4489710000000002,
          "cmd_pitch": 2.364076
        },
        {
          "t": 120,
          "expected_yaw": 1.44,
          "expected_pitch": 1.44,
          "real_yaw": -0.08509,
          "real_pitch": 0.042210000000000004,
          "cmd_yaw": 4.048971000000001,
          "cmd_pitch": 2.964076
        },
        {
          "t": 140,
          "expected_yaw": 1.9600000000000004,
          "expected_pitch": 1.9600000000000004,
          "real_yaw": -0.09179,
          "real_pitch": 0.04757,
          "cmd_yaw": 4.648971,
          "cmd_pitch": 3.564076
        },
        {
          "t": 160,
          "expected_yaw": 2.5500000000000003,
          "expected_pitch": 2.5500000000000003,
          "real_yaw": -0.09246,
          "real_pitch": 0.05494,
          "cmd_yaw": 5.248971,
          "cmd_pitch": 4.164076
        },
        {
          "t": 180,
          "expected_yaw": 3.15,
          "expected_pitch": 3.15,
          "real_yaw": -0.08509,
          "real_pitch": 0.06566,
          "cmd_yaw": 5.848971,
          "cmd_pitch": 4.764075999999999
        },
        {
          "t": 200,
          "expected_yaw": 3.7500000000000004,
          "expected_pitch": 3.7500000000000004,
          "real_yaw": -0.06767000000000001,
          "real_pitch": 0.08308,
          "cmd_yaw": 6.448970999999999,
          "cmd_pitch": 5.364075999999999
        },
        {
          "t": 220,
          "expected_yaw": 4.35,
          "expected_pitch": 4.35,
          "real_yaw": -0.03953,
          "real_pitch": 0.10921,
          "cmd_yaw": 7.048970999999999,
          "cmd_pitch": 5.964075999999999
        },
        {
          "t": 240,
          "expected_yaw": 4.949999999999999,
          "expected_pitch": 4.949999999999999,
          "real_yaw": 0.00134,
          "real_pitch": 0.14606,
          "cmd_yaw": 7.648970999999999,
          "cmd_pitch": 6.564075999999998
        },
        {
          "t": 260,
          "expected_yaw": 5.550000000000001,
          "expected_pitch": 5.550000000000001,
          "real_yaw": 0.05427,
          "real_pitch": 0.19497,
          "cmd_yaw": 8.248970999999997,
          "cmd_pitch": 7.164075999999998
        },
        {
          "t": 280,
          "expected_yaw": 6.15,
          "expected_pitch": 6.15,
          "real_yaw": 0.11993000000000001,
          "real_pitch": 0.25661,
          "cmd_yaw": 8.848970999999999,
          "cmd_pitch": 7.7640759999999975
        },
        {
          "t": 300,
          "expected_yaw": 6.75,
          "expected_pitch": 6.75,
          "real_yaw": 0.19832,
          "real_pitch": 0.33098,
          "cmd_yaw": 9.448970999999998,
          "cmd_pitch": 8.364075999999997
        },
        {
          "t": 320,
          "expected_yaw": 7.3500000000000005,
          "expected_pitch": 7.3500000000000005,
          "real_yaw": 0.28743,
          "real_pitch": 0.41808,
          "cmd_yaw": 10.048970999999998,
          "cmd_pitch": 8.964075999999997
        },
        {
          "t": 340,
          "expected_yaw": 7.950000000000001,
          "expected_pitch": 7.950000000000001,
          "real_yaw": 0.3886,
          "real_pitch": 0.51724,
          "cmd_yaw": 10.648970999999998,
          "cmd_pitch": 9.564075999999996
        },
        {
          "t": 360,
          "expected_yaw": 8.55,
          "expected_pitch": 8.55,
          "real_yaw": 0.50116,
          "real_pitch": 0.6277900000000001,
          "cmd_yaw": 11.248970999999997,
          "cmd_pitch": 10.164075999999996
        },
        {
          "t": 380,
          "expected_yaw": 9.15,
          "expected_pitch": 9.15,
          "real_yaw": 0.62511,
          "real_pitch": 0.74973,
          "cmd_yaw": 11.848970999999997,
          "cmd_pitch": 10.764075999999996
        },
        {
          "t": 400,
          "expected_yaw": 9.75,
          "expected_pitch": 9.75,
          "real_yaw": 0.7604500000000001,
          "real_pitch": 0.8830600000000001,
          "cmd_yaw": 12.448970999999997,
          "cmd_pitch": 11.364075999999995
        },
        {
          "t": 420,
          "expected_yaw": 10.350000000000001,
          "expected_pitch": 10.350000000000001,
          "real_yaw": 0.90718,
          "real_pitch": 1.0277800000000001,
          "cmd_yaw": 13.048970999999996,
          "cmd_pitch": 11.964075999999995
        },
        {
          "t": 440,
          "expected_yaw": 10.950000000000001,
          "expected_pitch": 10.950000000000001,
          "real_yaw": 1.06597,
          "real_pitch": 1.18389,
          "cmd_yaw": 13.648970999999996,
          "cmd_pitch": 12.564075999999995
        },
        {
          "t": 460,
          "expected_yaw": 11.55,
          "expected_pitch": 11.55,
          "real_yaw": 1.23682,
          "real_pitch": 1.35139,
          "cmd_yaw": 14.248970999999996,
          "cmd_pitch": 13.164075999999994
        },
        {
          "t": 480,
          "expected_yaw": 12.149999999999999,
          "expected_pitch": 12.149999999999999,
          "real_yaw": 1.41906,
          "real_pitch": 1.53095,
          "cmd_yaw": 14.848970999999995,
          "cmd_pitch": 13.764075999999994
        },
        {
          "t": 500,
          "expected_yaw": 12.75,
          "expected_pitch": 12.75,
          "real_yaw": 1.6147,
          "real_pitch": 1.7225700000000002,
          "cmd_yaw": 15.448970999999995,
          "cmd_pitch": 14.364075999999994
        },
        {
          "t": 520,
          "expected_yaw": 13.35,
          "expected_pitch": 13.35,
          "real_yaw": 1.82173,
          "real_pitch": 1.92692,
          "cmd_yaw": 16.048970999999995,
          "cmd_pitch": 14.964075999999993
        },
        {
          "t": 540,
          "expected_yaw": 13.950000000000001,
          "expected_pitch": 13.950000000000001,
          "real_yaw": 2.04082,
          "real_pitch": 2.1426600000000002,
          "cmd_yaw": 16.648970999999992,
          "cmd_pitch": 15.564075999999993
        },
        {
          "t": 560,
          "expected_yaw": 14.55,
          "expected_pitch": 14.55,
          "real_yaw": 2.27197,
          "real_pitch": 2.37113,
          "cmd_yaw": 17.248970999999994,
          "cmd_pitch": 16.164075999999994
        },
        {
          "t": 580,
          "expected_yaw": 15.149999999999999,
          "expected_pitch": 15.149999999999999,
          "real_yaw": 2.51518,
          "real_pitch": 2.61099,
          "cmd_yaw": 17.848970999999995,
          "cmd_pitch": 16.764075999999996
        },
        {
          "t": 600,
          "expected_yaw": 15.749999999999998,
          "expected_pitch": 15.749999999999998,
          "real_yaw": 2.7704500000000003,
          "real_pitch": 2.8635800000000002,
          "cmd_yaw": 18.448970999999997,
          "cmd_pitch": 17.364075999999997
        },
        {
          "t": 620,
          "expected_yaw": 16.35,
          "expected_pitch": 16.35,
          "real_yaw": 3.03778,
          "real_pitch": 3.12756,
          "cmd_yaw": 19.048970999999998,
          "cmd_pitch": 17.964076
        },
        {
          "t": 640,
          "expected_yaw": 16.95,
          "expected_pitch": 16.95,
          "real_yaw": 3.3165,
          "real_pitch": 3.40427,
          "cmd_yaw": 19.648971,
          "cmd_pitch": 18.564076
        },
        {
          "t": 660,
          "expected_yaw": 17.55,
          "expected_pitch": 17.55,
          "real_yaw": 3.60795,
          "real_pitch": 3.69237,
          "cmd_yaw": 20.248971,
          "cmd_pitch": 19.164076
        },
        {
          "t": 680,
          "expected_yaw": 18.15,
          "expected_pitch": 18.15,
          "real_yaw": 3.91079,
          "real_pitch": 3.99186,
          "cmd_yaw": 20.848971000000002,
          "cmd_pitch": 19.764076000000003
        },
        {
          "t": 700,
          "expected_yaw": 18.749999999999996,
          "expected_pitch": 18.749999999999996,
          "real_yaw": 4.22569,
          "real_pitch": 4.30408,
          "cmd_yaw": 21.448971000000004,
          "cmd_pitch": 20.364076000000004
        },
        {
          "t": 720,
          "expected_yaw": 19.349999999999998,
          "expected_pitch": 19.349999999999998,
          "real_yaw": 4.55265,
          "real_pitch": 4.62836,
          "cmd_yaw": 22.048971000000005,
          "cmd_pitch": 20.964076000000006
        },
        {
          "t": 740,
          "expected_yaw": 19.95,
          "expected_pitch": 19.95,
          "real_yaw": 4.89167,
          "real_pitch": 4.96403,
          "cmd_yaw": 22.648971000000007,
          "cmd_pitch": 21.564076000000007
        },
        {
          "t": 760,
          "expected_yaw": 20.55,
          "expected_pitch": 20.55,
          "real_yaw": 5.24275,
          "real_pitch": 5.31243,
          "cmd_yaw": 23.248971000000008,
          "cmd_pitch": 22.16407600000001
        },
        {
          "t": 780,
          "expected_yaw": 21.15,
          "expected_pitch": 21.15,
          "real_yaw": 5.6058900000000005,
          "real_pitch": 5.67222,
          "cmd_yaw": 23.84897100000001,
          "cmd_pitch": 22.76407600000001
        },
        {
          "t": 800,
          "expected_yaw": 21.75,
          "expected_pitch": 21.75,
          "real_yaw": 5.98109,
          "real_pitch": 6.0440700000000005,
          "cmd_yaw": 24.44897100000001,
          "cmd_pitch": 23.36407600000001
        },
        {
          "t": 820,
          "expected_yaw": 22.349999999999998,
          "expected_pitch": 22.349999999999998,
          "real_yaw": 6.36835,
          "real_pitch": 6.42798,
          "cmd_yaw": 25.048971000000012,
          "cmd_pitch": 23.964076000000013
        },
        {
          "t": 840,
          "expected_yaw": 22.95,
          "expected_pitch": 22.95,
          "real_yaw": 6.767,
          "real_pitch": 6.82462,
          "cmd_yaw": 25.648971000000014,
          "cmd_pitch": 24.564076000000014
        },
        {
          "t": 860,
          "expected_yaw": 23.549999999999997,
          "expected_pitch": 23.549999999999997,
          "real_yaw": 7.178380000000001,
          "real_pitch": 7.2326500000000005,
          "cmd_yaw": 26.248971000000015,
          "cmd_pitch": 25.164076000000016
        },
        {
          "t": 880,
          "expected_yaw": 24.15,
          "expected_pitch": 24.15,
          "real_yaw": 7.6011500000000005,
          "real_pitch": 7.6527400000000005,
          "cmd_yaw": 26.848971000000017,
          "cmd_pitch": 25.764076000000017
        },
        {
          "t": 900,
          "expected_yaw": 24.75,
          "expected_pitch": 24.75,
          "real_yaw": 8.03665,
          "real_pitch": 8.08489,
          "cmd_yaw": 27.448971000000018,
          "cmd_pitch": 26.36407600000002
        },
        {
          "t": 920,
          "expected_yaw": 25.35,
          "expected_pitch": 25.35,
          "real_yaw": 8.48354,
          "real_pitch": 8.52843,
          "cmd_yaw": 28.04897100000002,
          "cmd_pitch": 26.96407600000002
        },
        {
          "t": 940,
          "expected_yaw": 25.95,
          "expected_pitch": 25.95,
          "real_yaw": 8.942490000000001,
          "real_pitch": 8.9847,
          "cmd_yaw": 28.64897100000002,
          "cmd_pitch": 27.56407600000002
        },
        {
          "t": 960,
          "expected_yaw": 26.549999999999997,
          "expected_pitch": 26.549999999999997,
          "real_yaw": 9.4135,
          "real_pitch": 9.45303,
          "cmd_yaw": 29.248971000000022,
          "cmd_pitch": 28.164076000000023
        },
        {
          "t": 980,
          "expected_yaw": 27.15,
          "expected_pitch": 27.15,
          "real_yaw": 9.89657,
          "real_pitch": 9.93275,
          "cmd_yaw": 29.848971000000024,
          "cmd_pitch": 28.764076000000024
        },
        {
          "t": 1000,
          "expected_yaw": 27.75,
          "expected_pitch": 27.75,
          "real_yaw": 10.3917,
          "real_pitch": 10.4252,
          "cmd_yaw": 30.448971000000025,
          "cmd_pitch": 29.364076000000026
        },
        {
          "t": 1020,
          "expected_yaw": 28.35,
          "expected_pitch": 28.35,
          "real_yaw": 10.89889,
          "real_pitch": 10.92904,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1040,
          "expected_yaw": 28.95,
          "expected_pitch": 28.95,
          "real_yaw": 11.41747,
          "real_pitch": 11.44494,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1060,
          "expected_yaw": 29.55,
          "expected_pitch": 29.55,
          "real_yaw": 11.948780000000001,
          "real_pitch": 11.972900000000001,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1080,
          "expected_yaw": 30.150000000000002,
          "expected_pitch": 30.150000000000002,
          "real_yaw": 12.49215,
          "real_pitch": 12.512920000000001,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1100,
          "expected_yaw": 30.750000000000004,
          "expected_pitch": 30.750000000000004,
          "real_yaw": 13.04691,
          "real_pitch": 13.065000000000001,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1120,
          "expected_yaw": 31.35,
          "expected_pitch": 31.35,
          "real_yaw": 13.61373,
          "real_pitch": 13.62914,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1140,
          "expected_yaw": 31.949999999999996,
          "expected_pitch": 31.949999999999996,
          "real_yaw": 14.1906,
          "real_pitch": 14.204,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1160,
          "expected_yaw": 32.55,
          "expected_pitch": 32.55,
          "real_yaw": 14.776850000000001,
          "real_pitch": 14.78757,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1180,
          "expected_yaw": 33.150000000000006,
          "expected_pitch": 33.150000000000006,
          "real_yaw": 15.36913,
          "real_pitch": 15.37851,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1200,
          "expected_yaw": 33.75,
          "expected_pitch": 33.75,
          "real_yaw": 15.965430000000001,
          "real_pitch": 15.97414,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1220,
          "expected_yaw": 34.35,
          "expected_pitch": 34.35,
          "real_yaw": 16.56374,
          "real_pitch": 16.57178,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1240,
          "expected_yaw": 34.95,
          "expected_pitch": 34.95,
          "real_yaw": 17.16272,
          "real_pitch": 17.17076,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1260,
          "expected_yaw": 35.550000000000004,
          "expected_pitch": 35.550000000000004,
          "real_yaw": 17.76103,
          "real_pitch": 17.769740000000002,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1280,
          "expected_yaw": 36.150000000000006,
          "expected_pitch": 36.150000000000006,
          "real_yaw": 18.35934,
          "real_pitch": 18.36738,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1300,
          "expected_yaw": 36.75000000000001,
          "expected_pitch": 36.75000000000001,
          "real_yaw": 18.956310000000002,
          "real_pitch": 18.96502,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1320,
          "expected_yaw": 37.35,
          "expected_pitch": 37.35,
          "real_yaw": 19.55395,
          "real_pitch": 19.56199,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1340,
          "expected_yaw": 37.95,
          "expected_pitch": 37.95,
          "real_yaw": 20.15092,
          "real_pitch": 20.15963,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1360,
          "expected_yaw": 38.550000000000004,
          "expected_pitch": 38.550000000000004,
          "real_yaw": 20.74923,
          "real_pitch": 20.757270000000002,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1380,
          "expected_yaw": 39.15,
          "expected_pitch": 39.15,
          "real_yaw": 21.347540000000002,
          "real_pitch": 21.35558,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1400,
          "expected_yaw": 39.75,
          "expected_pitch": 39.75,
          "real_yaw": 21.94652,
          "real_pitch": 21.95456,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1420,
          "expected_yaw": 40.35,
          "expected_pitch": 40.35,
          "real_yaw": 22.54684,
          "real_pitch": 22.55421,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1440,
          "expected_yaw": 40.95,
          "expected_pitch": 40.95,
          "real_yaw": 23.14649,
          "real_pitch": 23.15453,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1460,
          "expected_yaw": 41.550000000000004,
          "expected_pitch": 41.550000000000004,
          "real_yaw": 23.74748,
          "real_pitch": 23.75485,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1480,
          "expected_yaw": 42.150000000000006,
          "expected_pitch": 42.150000000000006,
          "real_yaw": 24.3478,
          "real_pitch": 24.35517,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1500,
          "expected_yaw": 42.75,
          "expected_pitch": 42.75,
          "real_yaw": 24.94812,
          "real_pitch": 24.95549,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1520,
          "expected_yaw": 43.35,
          "expected_pitch": 43.35,
          "real_yaw": 25.54777,
          "real_pitch": 25.55581,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1540,
          "expected_yaw": 43.95,
          "expected_pitch": 43.95,
          "real_yaw": 26.14809,
          "real_pitch": 26.15546,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1560,
          "expected_yaw": 44.550000000000004,
          "expected_pitch": 44.550000000000004,
          "real_yaw": 26.74774,
          "real_pitch": 26.75578,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1580,
          "expected_yaw": 45.150000000000006,
          "expected_pitch": 45.150000000000006,
          "real_yaw": 27.34739,
          "real_pitch": 27.355430000000002,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1600,
          "expected_yaw": 45.75000000000001,
          "expected_pitch": 45.75000000000001,
          "real_yaw": 27.94704,
          "real_pitch": 27.955080000000002,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1620,
          "expected_yaw": 46.35000000000001,
          "expected_pitch": 46.35000000000001,
          "real_yaw": 28.54669,
          "real_pitch": 28.55473,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1640,
          "expected_yaw": 46.95,
          "expected_pitch": 46.95,
          "real_yaw": 29.14701,
          "real_pitch": 29.15505,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1660,
          "expected_yaw": 47.55,
          "expected_pitch": 47.55,
          "real_yaw": 29.746660000000002,
          "real_pitch": 29.7547,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1680,
          "expected_yaw": 48.15,
          "expected_pitch": 48.15,
          "real_yaw": 30.346980000000002,
          "real_pitch": 30.35502,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1700,
          "expected_yaw": 48.75,
          "expected_pitch": 48.75,
          "real_yaw": 30.947300000000002,
          "real_pitch": 30.95467,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1720,
          "expected_yaw": 49.35,
          "expected_pitch": 49.35,
          "real_yaw": 31.546950000000002,
          "real_pitch": 31.55499,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1740,
          "expected_yaw": 49.95,
          "expected_pitch": 49.95,
          "real_yaw": 32.14727,
          "real_pitch": 32.15464,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1760,
          "expected_yaw": 50.550000000000004,
          "expected_pitch": 50.550000000000004,
          "real_yaw": 32.74692,
          "real_pitch": 32.754960000000004,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1780,
          "expected_yaw": 51.150000000000006,
          "expected_pitch": 51.150000000000006,
          "real_yaw": 33.34724,
          "real_pitch": 33.35528,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1800,
          "expected_yaw": 51.75000000000001,
          "expected_pitch": 51.75000000000001,
          "real_yaw": 33.94689,
          "real_pitch": 33.954930000000004,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1820,
          "expected_yaw": 52.35,
          "expected_pitch": 52.35,
          "real_yaw": 34.54721,
          "real_pitch": 34.55525,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1840,
          "expected_yaw": 52.95,
          "expected_pitch": 52.95,
          "real_yaw": 35.146860000000004,
          "real_pitch": 35.1549,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1860,
          "expected_yaw": 53.550000000000004,
          "expected_pitch": 53.550000000000004,
          "real_yaw": 35.74718,
          "real_pitch": 35.75522,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1880,
          "expected_yaw": 54.15,
          "expected_pitch": 54.15,
          "real_yaw": 36.346830000000004,
          "real_pitch": 36.35487,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1900,
          "expected_yaw": 54.75,
          "expected_pitch": 54.75,
          "real_yaw": 36.94715,
          "real_pitch": 36.95519,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1920,
          "expected_yaw": 55.35,
          "expected_pitch": 55.35,
          "real_yaw": 37.546800000000005,
          "real_pitch": 37.55484,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1940,
          "expected_yaw": 55.95,
          "expected_pitch": 55.95,
          "real_yaw": 38.14712,
          "real_pitch": 38.15516,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1960,
          "expected_yaw": 56.550000000000004,
          "expected_pitch": 56.550000000000004,
          "real_yaw": 38.74677,
          "real_pitch": 38.75481,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1980,
          "expected_yaw": 57.150000000000006,
          "expected_pitch": 57.150000000000006,
          "real_yaw": 39.34709,
          "real_pitch": 39.35513,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2000,
          "expected_yaw": 57.75,
          "expected_pitch": 57.75,
          "real_yaw": 39.94741,
          "real_pitch": 39.95478,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2020,
          "expected_yaw": 58.35,
          "expected_pitch": 58.35,
          "real_yaw": 40.54706,
          "real_pitch": 40.5551,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2040,
          "expected_yaw": 58.95,
          "expected_pitch": 58.95,
          "real_yaw": 41.14738,
          "real_pitch": 41.15475,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2060,
          "expected_yaw": 59.550000000000004,
          "expected_pitch": 59.550000000000004,
          "real_yaw": 41.74703,
          "real_pitch": 41.75507,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2080,
          "expected_yaw": 60.150000000000006,
          "expected_pitch": 60.150000000000006,
          "real_yaw": 42.34735,
          "real_pitch": 42.35472,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2100,
          "expected_yaw": 60.75000000000001,
          "expected_pitch": 60.75000000000001,
          "real_yaw": 42.947,
          "real_pitch": 42.955040000000004,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2120,
          "expected_yaw": 61.35000000000001,
          "expected_pitch": 61.35000000000001,
          "real_yaw": 43.54732,
          "real_pitch": 43.55469,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2140,
          "expected_yaw": 61.95,
          "expected_pitch": 61.95,
          "real_yaw": 44.14697,
          "real_pitch": 44.155010000000004,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2160,
          "expected_yaw": 62.550000000000004,
          "expected_pitch": 62.550000000000004,
          "real_yaw": 44.74729,
          "real_pitch": 44.75466,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2180,
          "expected_yaw": 63.150000000000006,
          "expected_pitch": 63.150000000000006,
          "real_yaw": 45.346940000000004,
          "real_pitch": 45.354980000000005,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2200,
          "expected_yaw": 63.75000000000001,
          "expected_pitch": 63.75000000000001,
          "real_yaw": 45.94726,
          "real_pitch": 45.95463,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2220,
          "expected_yaw": 64.35000000000001,
          "expected_pitch": 64.35000000000001,
          "real_yaw": 46.546910000000004,
          "real_pitch": 46.55495,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2240,
          "expected_yaw": 64.95000000000002,
          "expected_pitch": 64.95000000000002,
          "real_yaw": 47.14723,
          "real_pitch": 47.15527,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2260,
          "expected_yaw": 65.55,
          "expected_pitch": 65.55,
          "real_yaw": 47.746880000000004,
          "real_pitch": 47.75492,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2280,
          "expected_yaw": 66.15,
          "expected_pitch": 66.15,
          "real_yaw": 48.3472,
          "real_pitch": 48.35524,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2300,
          "expected_yaw": 66.75,
          "expected_pitch": 66.75,
          "real_yaw": 48.946850000000005,
          "real_pitch": 48.95489,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2320,
          "expected_yaw": 67.35,
          "expected_pitch": 67.35,
          "real_yaw": 49.54717,
          "real_pitch": 49.55521,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2340,
          "expected_yaw": 67.95,
          "expected_pitch": 67.95,
          "real_yaw": 50.14682,
          "real_pitch": 50.15486,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2360,
          "expected_yaw": 68.55,
          "expected_pitch": 68.55,
          "real_yaw": 50.74714,
          "real_pitch": 50.75518,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2380,
          "expected_yaw": 69.15,
          "expected_pitch": 69.15,
          "real_yaw": 51.34679,
          "real_pitch": 51.35483,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2400,
          "expected_yaw": 69.75,
          "expected_pitch": 69.75,
          "real_yaw": 51.94711,
          "real_pitch": 51.95515,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2420,
          "expected_yaw": 70.35,
          "expected_pitch": 70.35,
          "real_yaw": 52.54676,
          "real_pitch": 52.5548,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2440,
          "expected_yaw": 70.95,
          "expected_pitch": 70.95,
          "real_yaw": 53.14708,
          "real_pitch": 53.155120000000004,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2460,
          "expected_yaw": 71.55,
          "expected_pitch": 71.55,
          "real_yaw": 53.7474,
          "real_pitch": 53.75477,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2480,
          "expected_yaw": 72.15,
          "expected_pitch": 72.15,
          "real_yaw": 54.34705,
          "real_pitch": 54.355090000000004,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2500,
          "expected_yaw": 72.75,
          "expected_pitch": 72.75,
          "real_yaw": 54.94737,
          "real_pitch": 54.95474,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2520,
          "expected_yaw": 73.35000000000001,
          "expected_pitch": 73.35000000000001,
          "real_yaw": 55.54702,
          "real_pitch": 55.555060000000005,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2540,
          "expected_yaw": 73.95,
          "expected_pitch": 73.95,
          "real_yaw": 56.14734,
          "real_pitch": 56.15471,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2560,
          "expected_yaw": 74.55000000000001,
          "expected_pitch": 74.55000000000001,
          "real_yaw": 56.746990000000004,
          "real_pitch": 56.755030000000005,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2580,
          "expected_yaw": 75.15,
          "expected_pitch": 75.15,
          "real_yaw": 57.34731,
          "real_pitch": 57.35468,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2600,
          "expected_yaw": 75.75,
          "expected_pitch": 75.75,
          "real_yaw": 57.946960000000004,
          "real_pitch": 57.955000000000005,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2620,
          "expected_yaw": 76.35000000000001,
          "expected_pitch": 76.35000000000001,
          "real_yaw": 58.54728,
          "real_pitch": 58.55465,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2640,
          "expected_yaw": 76.95,
          "expected_pitch": 76.95,
          "real_yaw": 59.146930000000005,
          "real_pitch": 59.15497,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2660,
          "expected_yaw": 77.55000000000001,
          "expected_pitch": 77.55000000000001,
          "real_yaw": 59.74725,
          "real_pitch": 59.75462,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2680,
          "expected_yaw": 78.13222222222224,
          "expected_pitch": 78.13222222222224,
          "real_yaw": 60.346900000000005,
          "real_pitch": 60.35494,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2700,
          "expected_yaw": 78.6388888888889,
          "expected_pitch": 78.6388888888889,
          "real_yaw": 60.94722,
          "real_pitch": 60.95526,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2720,
          "expected_yaw": 79.06555555555556,
          "expected_pitch": 79.06555555555556,
          "real_yaw": 61.546870000000006,
          "real_pitch": 61.55491,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2740,
          "expected_yaw": 79.41222222222223,
          "expected_pitch": 79.41222222222223,
          "real_yaw": 62.14719,
          "real_pitch": 62.15523,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2760,
          "expected_yaw": 79.67888888888889,
          "expected_pitch": 79.67888888888889,
          "real_yaw": 62.74684,
          "real_pitch": 62.75488,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2780,
          "expected_yaw": 79.86555555555556,
          "expected_pitch": 79.86555555555556,
          "real_yaw": 63.34716,
          "real_pitch": 63.3552,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2800,
          "expected_yaw": 79.97222222222223,
          "expected_pitch": 79.97222222222223,
          "real_yaw": 63.94681,
          "real_pitch": 63.95485,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2820,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 64.54713,
          "real_pitch": 64.55517,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2840,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 65.14678,
          "real_pitch": 65.15482,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2860,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 65.7471,
          "real_pitch": 65.75514,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2880,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 66.34675,
          "real_pitch": 66.35479000000001,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2900,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 66.94707,
          "real_pitch": 66.95511,
          "cmd_yaw": 30.19573100000001,
          "cmd_pitch": 29.24483599999991
        },
        {
          "t": 2920,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 67.54739000000001,
          "real_pitch": 67.55476,
          "cmd_yaw": 29.595731000000008,
          "cmd_pitch": 28.64483599999991
        },
        {
          "t": 2940,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 68.14704,
          "real_pitch": 68.15508,
          "cmd_yaw": 28.995731000000006,
          "cmd_pitch": 28.044835999999908
        },
        {
          "t": 2960,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 68.74736,
          "real_pitch": 68.75473000000001,
          "cmd_yaw": 28.395731000000005,
          "cmd_pitch": 27.444835999999906
        },
        {
          "t": 2980,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 69.34701,
          "real_pitch": 69.35505,
          "cmd_yaw": 27.795731000000004,
          "cmd_pitch": 26.844835999999905
        },
        {
          "t": 3000,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 69.94666000000001,
          "real_pitch": 69.9547,
          "cmd_yaw": 27.195731000000002,
          "cmd_pitch": 26.244835999999903
        },
        {
          "t": 3020,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 70.54497,
          "real_pitch": 70.55234,
          "cmd_yaw": 26.595731,
          "cmd_pitch": 25.644835999999902
        },
        {
          "t": 3040,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 71.13993,
          "real_pitch": 71.1473,
          "cmd_yaw": 25.995731,
          "cmd_pitch": 25.0448359999999
        },
        {
          "t": 3060,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 71.72886,
          "real_pitch": 71.73623,
          "cmd_yaw": 25.395730999999998,
          "cmd_pitch": 24.4448359999999
        },
        {
          "t": 3080,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 72.30975000000001,
          "real_pitch": 72.31712,
          "cmd_yaw": 24.795730999999996,
          "cmd_pitch": 23.844835999999898
        },
        {
          "t": 3100,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 72.88126,
          "real_pitch": 72.88796,
          "cmd_yaw": 24.195730999999995,
          "cmd_pitch": 23.244835999999896
        },
        {
          "t": 3120,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 73.44071,
          "real_pitch": 73.44741,
          "cmd_yaw": 23.595730999999994,
          "cmd_pitch": 22.644835999999895
        },
        {
          "t": 3140,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 73.9881,
          "real_pitch": 73.99413,
          "cmd_yaw": 22.995730999999992,
          "cmd_pitch": 22.044835999999894
        },
        {
          "t": 3160,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 74.52276,
          "real_pitch": 74.52879,
          "cmd_yaw": 22.39573099999999,
          "cmd_pitch": 21.444835999999892
        },
        {
          "t": 3180,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 75.04469,
          "real_pitch": 75.05072,
          "cmd_yaw": 21.79573099999999,
          "cmd_pitch": 20.84483599999989
        },
        {
          "t": 3200,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 75.55456000000001,
          "real_pitch": 75.55992,
          "cmd_yaw": 21.195730999999988,
          "cmd_pitch": 20.24483599999989
        },
        {
          "t": 3220,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 76.05304,
          "real_pitch": 76.05773,
          "cmd_yaw": 20.595730999999986,
          "cmd_pitch": 19.644835999999888
        },
        {
          "t": 3240,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 76.53946,
          "real_pitch": 76.54415,
          "cmd_yaw": 19.995730999999985,
          "cmd_pitch": 19.044835999999886
        },
        {
          "t": 3260,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 77.01449000000001,
          "real_pitch": 77.01918,
          "cmd_yaw": 19.395730999999984,
          "cmd_pitch": 18.444835999999885
        },
        {
          "t": 3280,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 77.4788,
          "real_pitch": 77.48282,
          "cmd_yaw": 18.795730999999982,
          "cmd_pitch": 17.844835999999884
        },
        {
          "t": 3300,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 77.93105,
          "real_pitch": 77.93507,
          "cmd_yaw": 18.19573099999998,
          "cmd_pitch": 17.244835999999882
        },
        {
          "t": 3320,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 78.37258,
          "real_pitch": 78.37593,
          "cmd_yaw": 17.59573099999998,
          "cmd_pitch": 16.64483599999988
        },
        {
          "t": 3340,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 78.80138000000001,
          "real_pitch": 78.80473,
          "cmd_yaw": 16.995730999999978,
          "cmd_pitch": 16.04483599999988
        },
        {
          "t": 3360,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 79.21879,
          "real_pitch": 79.22147,
          "cmd_yaw": 16.39573099999998,
          "cmd_pitch": 15.444835999999878
        },
        {
          "t": 3380,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 79.62347,
          "real_pitch": 79.62615000000001,
          "cmd_yaw": 15.79573099999998,
          "cmd_pitch": 14.844835999999878
        },
        {
          "t": 3400,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.01609,
          "real_pitch": 80.01877,
          "cmd_yaw": 15.19573099999998,
          "cmd_pitch": 14.244835999999879
        },
        {
          "t": 3420,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.39732000000001,
          "real_pitch": 80.39866,
          "cmd_yaw": 14.595730999999981,
          "cmd_pitch": 13.644835999999879
        },
        {
          "t": 3440,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.76582,
          "real_pitch": 80.76716,
          "cmd_yaw": 13.995730999999981,
          "cmd_pitch": 13.04483599999988
        },
        {
          "t": 3460,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 81.12226,
          "real_pitch": 81.1236,
          "cmd_yaw": 13.395730999999982,
          "cmd_pitch": 12.44483599999988
        },
        {
          "t": 3480,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 81.46664,
          "real_pitch": 81.46731,
          "cmd_yaw": 12.795730999999982,
          "cmd_pitch": 11.84483599999988
        },
        {
          "t": 3500,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 81.79896000000001,
          "real_pitch": 81.79963000000001,
          "cmd_yaw": 12.195730999999983,
          "cmd_pitch": 11.24483599999988
        },
        {
          "t": 3520,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 82.11989,
          "real_pitch": 82.11989,
          "cmd_yaw": 11.595730999999983,
          "cmd_pitch": 10.64483599999988
        },
        {
          "t": 3540,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 82.42876,
          "real_pitch": 82.42876,
          "cmd_yaw": 10.995730999999983,
          "cmd_pitch": 10.044835999999881
        },
        {
          "t": 3560,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 82.72557,
          "real_pitch": 82.7249,
          "cmd_yaw": 10.395730999999984,
          "cmd_pitch": 9.444835999999881
        },
        {
          "t": 3580,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 83.01032000000001,
          "real_pitch": 83.00965000000001,
          "cmd_yaw": 9.795730999999984,
          "cmd_pitch": 8.844835999999882
        },
        {
          "t": 3600,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 83.28301,
          "real_pitch": 83.28234,
          "cmd_yaw": 9.195730999999984,
          "cmd_pitch": 8.244835999999882
        },
        {
          "t": 3620,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 83.54364,
          "real_pitch": 83.5423,
          "cmd_yaw": 8.595730999999985,
          "cmd_pitch": 7.6448359999998825
        },
        {
          "t": 3640,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 83.79288,
          "real_pitch": 83.79087,
          "cmd_yaw": 7.995730999999985,
          "cmd_pitch": 7.044835999999883
        },
        {
          "t": 3660,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 84.02939,
          "real_pitch": 84.02738000000001,
          "cmd_yaw": 7.395730999999985,
          "cmd_pitch": 6.444835999999883
        },
        {
          "t": 3680,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 84.25384,
          "real_pitch": 84.25183,
          "cmd_yaw": 6.795730999999986,
          "cmd_pitch": 5.844835999999884
        },
        {
          "t": 3700,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 84.46690000000001,
          "real_pitch": 84.46422,
          "cmd_yaw": 6.195730999999986,
          "cmd_pitch": 5.244835999999884
        },
        {
          "t": 3720,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 84.66723,
          "real_pitch": 84.66455,
          "cmd_yaw": 5.5957309999999865,
          "cmd_pitch": 4.644835999999884
        },
        {
          "t": 3740,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 84.85617,
          "real_pitch": 84.85282000000001,
          "cmd_yaw": 4.995730999999987,
          "cmd_pitch": 4.044835999999885
        },
        {
          "t": 3760,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 85.03305,
          "real_pitch": 85.0297,
          "cmd_yaw": 4.395730999999986,
          "cmd_pitch": 3.4448359999998845
        },
        {
          "t": 3780,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 85.19787000000001,
          "real_pitch": 85.19385,
          "cmd_yaw": 3.795730999999986,
          "cmd_pitch": 2.8448359999998845
        },
        {
          "t": 3800,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 85.35063000000001,
          "real_pitch": 85.34661,
          "cmd_yaw": 3.195730999999986,
          "cmd_pitch": 2.2448359999998844
        },
        {
          "t": 3820,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 85.49133,
          "real_pitch": 85.48664000000001,
          "cmd_yaw": 2.595730999999986,
          "cmd_pitch": 1.6448359999998843
        },
        {
          "t": 3840,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 85.61997000000001,
          "real_pitch": 85.61528,
          "cmd_yaw": 1.995730999999986,
          "cmd_pitch": 1.0448359999998842
        },
        {
          "t": 3860,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 85.73655000000001,
          "real_pitch": 85.73186,
          "cmd_yaw": 1.395730999999986,
          "cmd_pitch": 0.44483599999988427
        },
        {
          "t": 3880,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 85.84174,
          "real_pitch": 85.83571,
          "cmd_yaw": 0.7957309999999861,
          "cmd_pitch": -0.1551640000001157
        },
        {
          "t": 3900,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 85.9342,
          "real_pitch": 85.92817000000001,
          "cmd_yaw": 0.1957309999999861,
          "cmd_pitch": -0.7551640000001156
        },
        {
          "t": 3920,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 86.01527,
          "real_pitch": 86.00857,
          "cmd_yaw": -0.40426900000001387,
          "cmd_pitch": -1.3551640000001157
        },
        {
          "t": 3940,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 86.08361000000001,
          "real_pitch": 86.07758,
          "cmd_yaw": -1.004269000000014,
          "cmd_pitch": -1.9551640000001158
        },
        {
          "t": 3960,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 86.14056000000001,
          "real_pitch": 86.13386,
          "cmd_yaw": -1.6042690000000142,
          "cmd_pitch": -2.555164000000116
        },
        {
          "t": 3980,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 86.18545,
          "real_pitch": 86.17808000000001,
          "cmd_yaw": -2.2042690000000142,
          "cmd_pitch": -3.155164000000116
        },
        {
          "t": 4000,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 86.21828000000001,
          "real_pitch": 86.21091,
          "cmd_yaw": -2.8042690000000143,
          "cmd_pitch": -3.755164000000116
        },
        {
          "t": 4020,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 86.23905,
          "real_pitch": 86.23101,
          "cmd_yaw": -3.404269000000014,
          "cmd_pitch": -4.355164000000116
        },
        {
          "t": 4040,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 86.24776,
          "real_pitch": 86.23972,
          "cmd_yaw": -4.004269000000013,
          "cmd_pitch": -4.955164000000115
        },
        {
          "t": 4060,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 86.24441,
          "real_pitch": 86.23570000000001,
          "cmd_yaw": -4.604269000000013,
          "cmd_pitch": -5.555164000000115
        },
        {
          "t": 4080,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 86.229,
          "real_pitch": 86.22029,
          "cmd_yaw": -5.2042690000000125,
          "cmd_pitch": -6.155164000000115
        },
        {
          "t": 4100,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 86.20153,
          "real_pitch": 86.19282,
          "cmd_yaw": -5.804269000000012,
          "cmd_pitch": -6.755164000000114
        },
        {
          "t": 4120,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 86.16267,
          "real_pitch": 86.15329,
          "cmd_yaw": -6.404269000000012,
          "cmd_pitch": -7.355164000000114
        },
        {
          "t": 4140,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 86.11108,
          "real_pitch": 86.10170000000001,
          "cmd_yaw": -7.004269000000011,
          "cmd_pitch": -7.955164000000114
        },
        {
          "t": 4160,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 86.0481,
          "real_pitch": 86.03805,
          "cmd_yaw": -7.604269000000011,
          "cmd_pitch": -8.555164000000113
        },
        {
          "t": 4180,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 85.97306,
          "real_pitch": 85.96234,
          "cmd_yaw": -8.20426900000001,
          "cmd_pitch": -9.155164000000113
        },
        {
          "t": 4200,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 85.88529,
          "real_pitch": 85.87457,
          "cmd_yaw": -8.80426900000001,
          "cmd_pitch": -9.755164000000113
        },
        {
          "t": 4220,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 85.78613,
          "real_pitch": 85.77541000000001,
          "cmd_yaw": -9.40426900000001,
          "cmd_pitch": -10.355164000000112
        },
        {
          "t": 4240,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 85.67491,
          "real_pitch": 85.66352,
          "cmd_yaw": -10.00426900000001,
          "cmd_pitch": -10.955164000000112
        },
        {
          "t": 4260,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 85.55163,
          "real_pitch": 85.54024,
          "cmd_yaw": -10.055368999999976,
          "cmd_pitch": -10.963383999999996
        },
        {
          "t": 4280,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 85.41629,
          "real_pitch": 85.40423,
          "cmd_yaw": -9.736449000000041,
          "cmd_pitch": -10.648483999999945
        },
        {
          "t": 4300,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 85.26956,
          "real_pitch": 85.25683000000001,
          "cmd_yaw": -9.39340900000001,
          "cmd_pitch": -10.300084000000004
        },
        {
          "t": 4320,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 85.1101,
          "real_pitch": 85.09737,
          "cmd_yaw": -9.031608999999966,
          "cmd_pitch": -9.936944000000073
        },
        {
          "t": 4340,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 84.93858,
          "real_pitch": 84.92585,
          "cmd_yaw": -8.63630900000003,
          "cmd_pitch": -9.545663999999936
        },
        {
          "t": 4360,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 84.75567000000001,
          "real_pitch": 84.74294,
          "cmd_yaw": -8.220908999999997,
          "cmd_pitch": -9.130263999999988
        },
        {
          "t": 4380,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 84.56338000000001,
          "real_pitch": 84.54998,
          "cmd_yaw": -7.7867490000000625,
          "cmd_pitch": -8.696104000000053
        },
        {
          "t": 4400,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 84.36305,
          "real_pitch": 84.34965,
          "cmd_yaw": -7.345889000000019,
          "cmd_pitch": -8.249884000000014
        },
        {
          "t": 4420,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 84.15937000000001,
          "real_pitch": 84.14597,
          "cmd_yaw": -6.896988999999953,
          "cmd_pitch": -7.805003999999945
        },
        {
          "t": 4440,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 83.95569,
          "real_pitch": 83.94296,
          "cmd_yaw": -6.469529000000071,
          "cmd_pitch": -7.3775440000000625
        },
        {
          "t": 4460,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 83.75536,
          "real_pitch": 83.7433,
          "cmd_yaw": -6.062168999999974,
          "cmd_pitch": -6.975543999999962
        },
        {
          "t": 4480,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 83.56173,
          "real_pitch": 83.54967,
          "cmd_yaw": -5.681608999999943,
          "cmd_pitch": -6.596324000000044
        },
        {
          "t": 4500,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 83.37547,
          "real_pitch": 83.36408,
          "cmd_yaw": -5.334549000000001,
          "cmd_pitch": -6.245244000000019
        },
        {
          "t": 4520,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 83.19859,
          "real_pitch": 83.18787,
          "cmd_yaw": -5.006249000000073,
          "cmd_pitch": -5.922303999999974
        },
        {
          "t": 4540,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 83.03109,
          "real_pitch": 83.02104,
          "cmd_yaw": -4.708768999999924,
          "cmd_pitch": -5.626164000000022
        },
        {
          "t": 4560,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 82.87230000000001,
          "real_pitch": 82.86292,
          "cmd_yaw": -4.430049000000073,
          "cmd_pitch": -5.348783999999972
        },
        {
          "t": 4580,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 82.72222000000001,
          "real_pitch": 82.71284,
          "cmd_yaw": -4.164729000000042,
          "cmd_pitch": -5.084804000000025
        },
        {
          "t": 4600,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 82.57951,
          "real_pitch": 82.5708,
          "cmd_yaw": -3.9168289999999986,
          "cmd_pitch": -4.832883999999984
        },
        {
          "t": 4620,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 82.44417,
          "real_pitch": 82.43613,
          "cmd_yaw": -3.6756289999999496,
          "cmd_pitch": -4.597044000000045
        },
        {
          "t": 4640,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 82.31553000000001,
          "real_pitch": 82.30749,
          "cmd_yaw": -3.4491690000000035,
          "cmd_pitch": -4.371924000000012
        },
        {
          "t": 4660,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 82.19359,
          "real_pitch": 82.18555,
          "cmd_yaw": -3.232089000000079,
          "cmd_pitch": -4.150823999999977
        },
        {
          "t": 4680,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 82.07701,
          "real_pitch": 82.06964,
          "cmd_yaw": -3.0284089999999453,
          "cmd_pitch": -3.9471440000000424
        },
        {
          "t": 4700,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 81.96646,
          "real_pitch": 81.95976,
          "cmd_yaw": -2.8274090000000087,
          "cmd_pitch": -3.7515040000000166
        },
        {
          "t": 4720,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 81.86127,
          "real_pitch": 81.85524000000001,
          "cmd_yaw": -2.642488999999975,
          "cmd_pitch": -3.567923999999982
        },
        {
          "t": 4740,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 81.76211,
          "real_pitch": 81.75608,
          "cmd_yaw": -2.46426900000005,
          "cmd_pitch": -3.391044000000056
        },
        {
          "t": 4760,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 81.66764,
          "real_pitch": 81.66228000000001,
          "cmd_yaw": -2.302129000000028,
          "cmd_pitch": -3.224883999999923
        },
        {
          "t": 4780,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 81.57853,
          "real_pitch": 81.57317,
          "cmd_yaw": -2.1413290000000047,
          "cmd_pitch": -3.069444000000095
        },
        {
          "t": 4800,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 81.49411,
          "real_pitch": 81.48875,
          "cmd_yaw": -1.9952689999999706,
          "cmd_pitch": -2.9193639999999785
        },
        {
          "t": 4820,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 81.41438000000001,
          "real_pitch": 81.40969,
          "cmd_yaw": -1.8545690000000463,
          "cmd_pitch": -2.7786639999999405
        },
        {
          "t": 4840,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 81.33867000000001,
          "real_pitch": 81.33398,
          "cmd_yaw": -1.7232490000000298,
          "cmd_pitch": -2.6527040000000053
        },
        {
          "t": 4860,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 81.26765,
          "real_pitch": 81.26296,
          "cmd_yaw": -1.5959490000000103,
          "cmd_pitch": -2.5213839999999887
        },
        {
          "t": 4880,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 81.19998,
          "real_pitch": 81.19596,
          "cmd_yaw": -1.4820489999999809,
          "cmd_pitch": -2.407484000000073
        },
        {
          "t": 4900,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 81.13566,
          "real_pitch": 81.13164,
          "cmd_yaw": -1.3668089999999524,
          "cmd_pitch": -2.2976039999999553
        },
        {
          "t": 4920,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 81.07536,
          "real_pitch": 81.07134,
          "cmd_yaw": -1.2582690000000327,
          "cmd_pitch": -2.1850440000000386
        },
        {
          "t": 4940,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 81.01774,
          "real_pitch": 81.01439,
          "cmd_yaw": -1.1617890000000188,
          "cmd_pitch": -2.0885640000000247
        },
        {
          "t": 4960,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.96347,
          "real_pitch": 80.96012,
          "cmd_yaw": -1.062629000000007,
          "cmd_pitch": -1.9947640000000089
        },
        {
          "t": 4980,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.91188,
          "real_pitch": 80.90853,
          "cmd_yaw": -0.974188999999987,
          "cmd_pitch": -1.902303999999992
        },
        {
          "t": 5000,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.86297,
          "real_pitch": 80.86029,
          "cmd_yaw": -0.8870889999999662,
          "cmd_pitch": -1.8152039999999712
        },
        {
          "t": 5020,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.81674,
          "real_pitch": 80.81406,
          "cmd_yaw": -0.805349000000055,
          "cmd_pitch": -1.738824000000056
        },
        {
          "t": 5040,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.77319,
          "real_pitch": 80.77051,
          "cmd_yaw": -0.728968999999941,
          "cmd_pitch": -1.658423999999945
        },
        {
          "t": 5060,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.73165,
          "real_pitch": 80.72964,
          "cmd_yaw": -0.657949000000022,
          "cmd_pitch": -1.587404000000026
        },
        {
          "t": 5080,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.69279,
          "real_pitch": 80.69011,
          "cmd_yaw": -0.5869290000000177,
          "cmd_pitch": -1.5217440000000177
        },
        {
          "t": 5100,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.65594,
          "real_pitch": 80.65326,
          "cmd_yaw": -0.5252890000000064,
          "cmd_pitch": -1.4507240000000134
        },
        {
          "t": 5120,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.62043,
          "real_pitch": 80.61842,
          "cmd_yaw": -0.4636489999999952,
          "cmd_pitch": -1.3931039999999992
        },
        {
          "t": 5140,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.58760000000001,
          "real_pitch": 80.58559,
          "cmd_yaw": -0.40066899999998495,
          "cmd_pitch": -1.335483999999985
        },
        {
          "t": 5160,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.55611,
          "real_pitch": 80.5541,
          "cmd_yaw": -0.3510890000000785,
          "cmd_pitch": -1.2818839999999678
        },
        {
          "t": 5180,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.52663,
          "real_pitch": 80.52462,
          "cmd_yaw": -0.296148999999977,
          "cmd_pitch": -1.2269440000000653
        },
        {
          "t": 5200,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.49849,
          "real_pitch": 80.49648,
          "cmd_yaw": -0.24924899999995487,
          "cmd_pitch": -1.180043999999958
        },
        {
          "t": 5220,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.47169000000001,
          "real_pitch": 80.46968,
          "cmd_yaw": -0.2010090000000474,
          "cmd_pitch": -1.1318040000000504
        },
        {
          "t": 5240,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.44623,
          "real_pitch": 80.44489,
          "cmd_yaw": -0.15544900000005268,
          "cmd_pitch": -1.086243999999942
        },
        {
          "t": 5260,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.42278,
          "real_pitch": 80.42144,
          "cmd_yaw": -0.1125689999999423,
          "cmd_pitch": -1.0487240000000266
        },
        {
          "t": 5280,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.4,
          "real_pitch": 80.39866,
          "cmd_yaw": -0.07772900000002492,
          "cmd_pitch": -1.009864000000027
        },
        {
          "t": 5300,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.37856000000001,
          "real_pitch": 80.37722000000001,
          "cmd_yaw": -0.03618900000002723,
          "cmd_pitch": -0.9683240000000293
        },
        {
          "t": 5320,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.35846000000001,
          "real_pitch": 80.35712000000001,
          "cmd_yaw": -0.0013490000000245805,
          "cmd_pitch": -0.9334840000000266
        },
        {
          "t": 5340,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.33903000000001,
          "real_pitch": 80.33836000000001,
          "cmd_yaw": 0.03081099999998005,
          "cmd_pitch": -0.901324000000022
        },
        {
          "t": 5360,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.32094000000001,
          "real_pitch": 80.32027000000001,
          "cmd_yaw": 0.0656509999999827,
          "cmd_pitch": -0.8718440000000154
        },
        {
          "t": 5380,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.30419,
          "real_pitch": 80.30285,
          "cmd_yaw": 0.0937909999999903,
          "cmd_pitch": -0.8396840000000108
        },
        {
          "t": 5400,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.28744,
          "real_pitch": 80.28677,
          "cmd_yaw": 0.11925099999999988,
          "cmd_pitch": -0.8088640000000051
        },
        {
          "t": 5420,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.27203,
          "real_pitch": 80.27136,
          "cmd_yaw": 0.15275100000000352,
          "cmd_pitch": -0.7847439999999946
        },
        {
          "t": 5440,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.25796,
          "real_pitch": 80.25662,
          "cmd_yaw": 0.1755310000000151,
          "cmd_pitch": -0.757943999999986
        },
        {
          "t": 5460,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.24389000000001,
          "real_pitch": 80.24322000000001,
          "cmd_yaw": 0.19563100000002864,
          "cmd_pitch": -0.7324839999999764
        },
        {
          "t": 5480,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.23116,
          "real_pitch": 80.22982,
          "cmd_yaw": 0.22377099999992256,
          "cmd_pitch": -0.7137240000000755
        },
        {
          "t": 5500,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.21843,
          "real_pitch": 80.21776,
          "cmd_yaw": 0.24119100000002336,
          "cmd_pitch": -0.6869239999999817
        },
        {
          "t": 5520,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.20704,
          "real_pitch": 80.20637,
          "cmd_yaw": 0.26665100000003295,
          "cmd_pitch": -0.6708439999999651
        },
        {
          "t": 5540,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.19565,
          "real_pitch": 80.19498,
          "cmd_yaw": 0.2813909999999368,
          "cmd_pitch": -0.6520840000000643
        },
        {
          "t": 5560,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.18560000000001,
          "real_pitch": 80.18493000000001,
          "cmd_yaw": 0.3041710000000336,
          "cmd_pitch": -0.6293039999999674
        },
        {
          "t": 5580,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.17555,
          "real_pitch": 80.17488,
          "cmd_yaw": 0.3162309999999394,
          "cmd_pitch": -0.6172440000000616
        },
        {
          "t": 5600,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.16617000000001,
          "real_pitch": 80.16550000000001,
          "cmd_yaw": 0.33633100000003824,
          "cmd_pitch": -0.5971439999999628
        },
        {
          "t": 5620,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.15746,
          "real_pitch": 80.15679,
          "cmd_yaw": 0.35107099999994207,
          "cmd_pitch": -0.582404000000059
        },
        {
          "t": 5640,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.14875,
          "real_pitch": 80.14808000000001,
          "cmd_yaw": 0.36447100000004584,
          "cmd_pitch": -0.5690039999999552
        },
        {
          "t": 5660,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.14071,
          "real_pitch": 80.14004,
          "cmd_yaw": 0.3818909999999477,
          "cmd_pitch": -0.5515840000000534
        },
        {
          "t": 5680,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.13334,
          "real_pitch": 80.13267,
          "cmd_yaw": 0.39395100000005245,
          "cmd_pitch": -0.5395239999999486
        },
        {
          "t": 5700,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.12597000000001,
          "real_pitch": 80.12597000000001,
          "cmd_yaw": 0.40467099999995926,
          "cmd_pitch": -0.5288040000000418
        },
        {
          "t": 5720,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.11927,
          "real_pitch": 80.11927,
          "cmd_yaw": 0.41941099999994835,
          "cmd_pitch": -0.5194240000000487
        },
        {
          "t": 5740,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.11324,
          "real_pitch": 80.11257,
          "cmd_yaw": 0.4287910000000551,
          "cmd_pitch": -0.506023999999945
        },
        {
          "t": 5760,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.10721000000001,
          "real_pitch": 80.10654000000001,
          "cmd_yaw": 0.4368309999999639,
          "cmd_pitch": -0.4926240000000401
        },
        {
          "t": 5780,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.10118,
          "real_pitch": 80.10118,
          "cmd_yaw": 0.44889099999995496,
          "cmd_pitch": -0.48458400000004603
        },
        {
          "t": 5800,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.09582,
          "real_pitch": 80.09582,
          "cmd_yaw": 0.46095100000005973,
          "cmd_pitch": -0.4778839999999373
        },
        {
          "t": 5820,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.09113,
          "real_pitch": 80.09046000000001,
          "cmd_yaw": 0.4676509999999695,
          "cmd_pitch": -0.4671640000000305
        },
        {
          "t": 5840,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.08577,
          "real_pitch": 80.08577,
          "cmd_yaw": 0.47301099999996554,
          "cmd_pitch": -0.45644400000003843
        },
        {
          "t": 5860,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.08108,
          "real_pitch": 80.08108,
          "cmd_yaw": 0.4877510000000683,
          "cmd_pitch": -0.4510839999999287
        },
        {
          "t": 5880,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.07706,
          "real_pitch": 80.07639,
          "cmd_yaw": 0.4931109999999791,
          "cmd_pitch": -0.4417040000000209
        },
        {
          "t": 5900,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.07304,
          "real_pitch": 80.07237,
          "cmd_yaw": 0.4971309999999761,
          "cmd_pitch": -0.43232400000002785
        },
        {
          "t": 5920,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.06902000000001,
          "real_pitch": 80.06902000000001,
          "cmd_yaw": 0.5051709999999702,
          "cmd_pitch": -0.4283040000000308
        },
        {
          "t": 5940,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.06567,
          "real_pitch": 80.065,
          "cmd_yaw": 0.5132109999999642,
          "cmd_pitch": -0.4256240000000328
        },
        {
          "t": 5960,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.06165,
          "real_pitch": 80.06165,
          "cmd_yaw": 0.5158910000000759,
          "cmd_pitch": -0.41356399999992804
        },
        {
          "t": 5980,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.0583,
          "real_pitch": 80.0583,
          "cmd_yaw": 0.5279509999999817,
          "cmd_pitch": -0.4108840000000153
        },
        {
          "t": 6000,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.05562,
          "real_pitch": 80.05495,
          "cmd_yaw": 0.5306309999999798,
          "cmd_pitch": -0.40418400000002025
        }
      ]
    },
    {
      "id": "d30_axis_current",
      "name": "30° одна ось Z · текущий ff",
      "cfg": {
        "stepDeg": 30,
        "diagonal": false,
        "controlLaw": "ff",
        "durationMs": 6000
      },
      "notes": "Текущий закон (production-совместимый ff), калиброванные константы.",
      "metrics": {
        "overshootX": 0,
        "overshootZ": 6.2805,
        "finalErrX": 0,
        "finalErrZ": -0.00059,
        "cmdFlip": 0,
        "TV": 0,
        "maxDeviationFromLine": 0,
        "deviationAtMs": 0,
        "numberOfZSignChanges": 2,
        "settleMs": 3820,
        "T_phys": 1331
      },
      "theory": {
        "T_min": 1331,
        "T_move": 1150,
        "deadTimeMs": 181,
        "regime": "trapezoid",
        "a_eff": 200,
        "platform": "rk3588_mali"
      },
      "samples": [
        {
          "t": 0,
          "expected_yaw": 0,
          "expected_pitch": 0,
          "real_yaw": -0.01273,
          "real_pitch": 0,
          "cmd_yaw": 0.627131,
          "cmd_pitch": 0
        },
        {
          "t": 20,
          "expected_yaw": 0.04,
          "expected_pitch": 0,
          "real_yaw": -0.02479,
          "real_pitch": 0,
          "cmd_yaw": 1.0489709999999999,
          "cmd_pitch": 0
        },
        {
          "t": 40,
          "expected_yaw": 0.16,
          "expected_pitch": 0,
          "real_yaw": -0.03752,
          "real_pitch": 0,
          "cmd_yaw": 1.648971,
          "cmd_pitch": 0
        },
        {
          "t": 60,
          "expected_yaw": 0.36,
          "expected_pitch": 0,
          "real_yaw": -0.05025,
          "real_pitch": 0,
          "cmd_yaw": 2.248971,
          "cmd_pitch": 0
        },
        {
          "t": 80,
          "expected_yaw": 0.64,
          "expected_pitch": 0,
          "real_yaw": -0.06298000000000001,
          "real_pitch": 0,
          "cmd_yaw": 2.848971,
          "cmd_pitch": 0
        },
        {
          "t": 100,
          "expected_yaw": 1,
          "expected_pitch": 0,
          "real_yaw": -0.07437,
          "real_pitch": 0,
          "cmd_yaw": 3.4489710000000002,
          "cmd_pitch": 0
        },
        {
          "t": 120,
          "expected_yaw": 1.44,
          "expected_pitch": 0,
          "real_yaw": -0.08509,
          "real_pitch": 0,
          "cmd_yaw": 4.048971000000001,
          "cmd_pitch": 0
        },
        {
          "t": 140,
          "expected_yaw": 1.9600000000000004,
          "expected_pitch": 0,
          "real_yaw": -0.09179,
          "real_pitch": 0,
          "cmd_yaw": 4.648971,
          "cmd_pitch": 0
        },
        {
          "t": 160,
          "expected_yaw": 2.5500000000000003,
          "expected_pitch": 0,
          "real_yaw": -0.09246,
          "real_pitch": 0,
          "cmd_yaw": 5.248971,
          "cmd_pitch": 0
        },
        {
          "t": 180,
          "expected_yaw": 3.15,
          "expected_pitch": 0,
          "real_yaw": -0.08509,
          "real_pitch": 0,
          "cmd_yaw": 5.848971,
          "cmd_pitch": 0
        },
        {
          "t": 200,
          "expected_yaw": 3.7500000000000004,
          "expected_pitch": 0,
          "real_yaw": -0.06767000000000001,
          "real_pitch": 0,
          "cmd_yaw": 6.448970999999999,
          "cmd_pitch": 0
        },
        {
          "t": 220,
          "expected_yaw": 4.35,
          "expected_pitch": 0,
          "real_yaw": -0.03953,
          "real_pitch": 0,
          "cmd_yaw": 7.048970999999999,
          "cmd_pitch": 0
        },
        {
          "t": 240,
          "expected_yaw": 4.949999999999999,
          "expected_pitch": 0,
          "real_yaw": 0.00134,
          "real_pitch": 0,
          "cmd_yaw": 7.648970999999999,
          "cmd_pitch": 0
        },
        {
          "t": 260,
          "expected_yaw": 5.550000000000001,
          "expected_pitch": 0,
          "real_yaw": 0.05427,
          "real_pitch": 0,
          "cmd_yaw": 8.248970999999997,
          "cmd_pitch": 0
        },
        {
          "t": 280,
          "expected_yaw": 6.15,
          "expected_pitch": 0,
          "real_yaw": 0.11993000000000001,
          "real_pitch": 0,
          "cmd_yaw": 8.848970999999999,
          "cmd_pitch": 0
        },
        {
          "t": 300,
          "expected_yaw": 6.75,
          "expected_pitch": 0,
          "real_yaw": 0.19832,
          "real_pitch": 0,
          "cmd_yaw": 9.448970999999998,
          "cmd_pitch": 0
        },
        {
          "t": 320,
          "expected_yaw": 7.3500000000000005,
          "expected_pitch": 0,
          "real_yaw": 0.28743,
          "real_pitch": 0,
          "cmd_yaw": 10.048970999999998,
          "cmd_pitch": 0
        },
        {
          "t": 340,
          "expected_yaw": 7.950000000000001,
          "expected_pitch": 0,
          "real_yaw": 0.3886,
          "real_pitch": 0,
          "cmd_yaw": 10.648970999999998,
          "cmd_pitch": 0
        },
        {
          "t": 360,
          "expected_yaw": 8.55,
          "expected_pitch": 0,
          "real_yaw": 0.50116,
          "real_pitch": 0,
          "cmd_yaw": 11.248970999999997,
          "cmd_pitch": 0
        },
        {
          "t": 380,
          "expected_yaw": 9.15,
          "expected_pitch": 0,
          "real_yaw": 0.62511,
          "real_pitch": 0,
          "cmd_yaw": 11.848970999999997,
          "cmd_pitch": 0
        },
        {
          "t": 400,
          "expected_yaw": 9.75,
          "expected_pitch": 0,
          "real_yaw": 0.7604500000000001,
          "real_pitch": 0,
          "cmd_yaw": 12.448970999999997,
          "cmd_pitch": 0
        },
        {
          "t": 420,
          "expected_yaw": 10.350000000000001,
          "expected_pitch": 0,
          "real_yaw": 0.90718,
          "real_pitch": 0,
          "cmd_yaw": 13.048970999999996,
          "cmd_pitch": 0
        },
        {
          "t": 440,
          "expected_yaw": 10.950000000000001,
          "expected_pitch": 0,
          "real_yaw": 1.06597,
          "real_pitch": 0,
          "cmd_yaw": 13.648970999999996,
          "cmd_pitch": 0
        },
        {
          "t": 460,
          "expected_yaw": 11.55,
          "expected_pitch": 0,
          "real_yaw": 1.23682,
          "real_pitch": 0,
          "cmd_yaw": 14.248970999999996,
          "cmd_pitch": 0
        },
        {
          "t": 480,
          "expected_yaw": 12.149999999999999,
          "expected_pitch": 0,
          "real_yaw": 1.41906,
          "real_pitch": 0,
          "cmd_yaw": 14.848970999999995,
          "cmd_pitch": 0
        },
        {
          "t": 500,
          "expected_yaw": 12.75,
          "expected_pitch": 0,
          "real_yaw": 1.6147,
          "real_pitch": 0,
          "cmd_yaw": 15.448970999999995,
          "cmd_pitch": 0
        },
        {
          "t": 520,
          "expected_yaw": 13.35,
          "expected_pitch": 0,
          "real_yaw": 1.82173,
          "real_pitch": 0,
          "cmd_yaw": 16.048970999999995,
          "cmd_pitch": 0
        },
        {
          "t": 540,
          "expected_yaw": 13.950000000000001,
          "expected_pitch": 0,
          "real_yaw": 2.04082,
          "real_pitch": 0,
          "cmd_yaw": 16.648970999999992,
          "cmd_pitch": 0
        },
        {
          "t": 560,
          "expected_yaw": 14.55,
          "expected_pitch": 0,
          "real_yaw": 2.27197,
          "real_pitch": 0,
          "cmd_yaw": 17.248970999999994,
          "cmd_pitch": 0
        },
        {
          "t": 580,
          "expected_yaw": 15.149999999999999,
          "expected_pitch": 0,
          "real_yaw": 2.51518,
          "real_pitch": 0,
          "cmd_yaw": 17.848970999999995,
          "cmd_pitch": 0
        },
        {
          "t": 600,
          "expected_yaw": 15.749999999999998,
          "expected_pitch": 0,
          "real_yaw": 2.7704500000000003,
          "real_pitch": 0,
          "cmd_yaw": 18.448970999999997,
          "cmd_pitch": 0
        },
        {
          "t": 620,
          "expected_yaw": 16.35,
          "expected_pitch": 0,
          "real_yaw": 3.03778,
          "real_pitch": 0,
          "cmd_yaw": 19.048970999999998,
          "cmd_pitch": 0
        },
        {
          "t": 640,
          "expected_yaw": 16.95,
          "expected_pitch": 0,
          "real_yaw": 3.3165,
          "real_pitch": 0,
          "cmd_yaw": 19.648971,
          "cmd_pitch": 0
        },
        {
          "t": 660,
          "expected_yaw": 17.55,
          "expected_pitch": 0,
          "real_yaw": 3.60795,
          "real_pitch": 0,
          "cmd_yaw": 20.248971,
          "cmd_pitch": 0
        },
        {
          "t": 680,
          "expected_yaw": 18.15,
          "expected_pitch": 0,
          "real_yaw": 3.91079,
          "real_pitch": 0,
          "cmd_yaw": 20.848971000000002,
          "cmd_pitch": 0
        },
        {
          "t": 700,
          "expected_yaw": 18.749999999999996,
          "expected_pitch": 0,
          "real_yaw": 4.22569,
          "real_pitch": 0,
          "cmd_yaw": 21.448971000000004,
          "cmd_pitch": 0
        },
        {
          "t": 720,
          "expected_yaw": 19.349999999999998,
          "expected_pitch": 0,
          "real_yaw": 4.55265,
          "real_pitch": 0,
          "cmd_yaw": 22.048971000000005,
          "cmd_pitch": 0
        },
        {
          "t": 740,
          "expected_yaw": 19.95,
          "expected_pitch": 0,
          "real_yaw": 4.89167,
          "real_pitch": 0,
          "cmd_yaw": 22.648971000000007,
          "cmd_pitch": 0
        },
        {
          "t": 760,
          "expected_yaw": 20.55,
          "expected_pitch": 0,
          "real_yaw": 5.24275,
          "real_pitch": 0,
          "cmd_yaw": 23.248971000000008,
          "cmd_pitch": 0
        },
        {
          "t": 780,
          "expected_yaw": 21.15,
          "expected_pitch": 0,
          "real_yaw": 5.6058900000000005,
          "real_pitch": 0,
          "cmd_yaw": 23.84897100000001,
          "cmd_pitch": 0
        },
        {
          "t": 800,
          "expected_yaw": 21.75,
          "expected_pitch": 0,
          "real_yaw": 5.98109,
          "real_pitch": 0,
          "cmd_yaw": 24.44897100000001,
          "cmd_pitch": 0
        },
        {
          "t": 820,
          "expected_yaw": 22.349999999999998,
          "expected_pitch": 0,
          "real_yaw": 6.36835,
          "real_pitch": 0,
          "cmd_yaw": 25.048971000000012,
          "cmd_pitch": 0
        },
        {
          "t": 840,
          "expected_yaw": 22.95,
          "expected_pitch": 0,
          "real_yaw": 6.767,
          "real_pitch": 0,
          "cmd_yaw": 25.648971000000014,
          "cmd_pitch": 0
        },
        {
          "t": 860,
          "expected_yaw": 23.549999999999997,
          "expected_pitch": 0,
          "real_yaw": 7.178380000000001,
          "real_pitch": 0,
          "cmd_yaw": 26.248971000000015,
          "cmd_pitch": 0
        },
        {
          "t": 880,
          "expected_yaw": 24.15,
          "expected_pitch": 0,
          "real_yaw": 7.6011500000000005,
          "real_pitch": 0,
          "cmd_yaw": 26.848971000000017,
          "cmd_pitch": 0
        },
        {
          "t": 900,
          "expected_yaw": 24.75,
          "expected_pitch": 0,
          "real_yaw": 8.03665,
          "real_pitch": 0,
          "cmd_yaw": 27.448971000000018,
          "cmd_pitch": 0
        },
        {
          "t": 920,
          "expected_yaw": 25.35,
          "expected_pitch": 0,
          "real_yaw": 8.48354,
          "real_pitch": 0,
          "cmd_yaw": 28.04897100000002,
          "cmd_pitch": 0
        },
        {
          "t": 940,
          "expected_yaw": 25.95,
          "expected_pitch": 0,
          "real_yaw": 8.942490000000001,
          "real_pitch": 0,
          "cmd_yaw": 28.64897100000002,
          "cmd_pitch": 0
        },
        {
          "t": 960,
          "expected_yaw": 26.549999999999997,
          "expected_pitch": 0,
          "real_yaw": 9.4135,
          "real_pitch": 0,
          "cmd_yaw": 29.248971000000022,
          "cmd_pitch": 0
        },
        {
          "t": 980,
          "expected_yaw": 27.15,
          "expected_pitch": 0,
          "real_yaw": 9.89657,
          "real_pitch": 0,
          "cmd_yaw": 29.848971000000024,
          "cmd_pitch": 0
        },
        {
          "t": 1000,
          "expected_yaw": 27.750000000000004,
          "expected_pitch": 0,
          "real_yaw": 10.3917,
          "real_pitch": 0,
          "cmd_yaw": 30.448971000000025,
          "cmd_pitch": 0
        },
        {
          "t": 1020,
          "expected_yaw": 28.310000000000002,
          "expected_pitch": 0,
          "real_yaw": 10.89889,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1040,
          "expected_yaw": 28.790000000000003,
          "expected_pitch": 0,
          "real_yaw": 11.41747,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1060,
          "expected_yaw": 29.19,
          "expected_pitch": 0,
          "real_yaw": 11.948780000000001,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1080,
          "expected_yaw": 29.51,
          "expected_pitch": 0,
          "real_yaw": 12.49215,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1100,
          "expected_yaw": 29.75,
          "expected_pitch": 0,
          "real_yaw": 13.04691,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1120,
          "expected_yaw": 29.91,
          "expected_pitch": 0,
          "real_yaw": 13.61373,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1140,
          "expected_yaw": 29.99,
          "expected_pitch": 0,
          "real_yaw": 14.1906,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1160,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 14.776850000000001,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1180,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 15.36913,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1200,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 15.965430000000001,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1220,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 16.56374,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1240,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 17.16272,
          "real_pitch": 0,
          "cmd_yaw": 30.027130999999997,
          "cmd_pitch": 0
        },
        {
          "t": 1260,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 17.76103,
          "real_pitch": 0,
          "cmd_yaw": 29.427130999999996,
          "cmd_pitch": 0
        },
        {
          "t": 1280,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 18.35934,
          "real_pitch": 0,
          "cmd_yaw": 28.827130999999994,
          "cmd_pitch": 0
        },
        {
          "t": 1300,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 18.956310000000002,
          "real_pitch": 0,
          "cmd_yaw": 28.227130999999993,
          "cmd_pitch": 0
        },
        {
          "t": 1320,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 19.55395,
          "real_pitch": 0,
          "cmd_yaw": 27.62713099999999,
          "cmd_pitch": 0
        },
        {
          "t": 1340,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 20.15025,
          "real_pitch": 0,
          "cmd_yaw": 27.02713099999999,
          "cmd_pitch": 0
        },
        {
          "t": 1360,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 20.74588,
          "real_pitch": 0,
          "cmd_yaw": 26.42713099999999,
          "cmd_pitch": 0
        },
        {
          "t": 1380,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 21.338160000000002,
          "real_pitch": 0,
          "cmd_yaw": 25.827130999999987,
          "cmd_pitch": 0
        },
        {
          "t": 1400,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 21.92508,
          "real_pitch": 0,
          "cmd_yaw": 25.227130999999986,
          "cmd_pitch": 0
        },
        {
          "t": 1420,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 22.50329,
          "real_pitch": 0,
          "cmd_yaw": 24.627130999999984,
          "cmd_pitch": 0
        },
        {
          "t": 1440,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 23.07212,
          "real_pitch": 0,
          "cmd_yaw": 24.027130999999983,
          "cmd_pitch": 0
        },
        {
          "t": 1460,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 23.628890000000002,
          "real_pitch": 0,
          "cmd_yaw": 23.42713099999998,
          "cmd_pitch": 0
        },
        {
          "t": 1480,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 24.17293,
          "real_pitch": 0,
          "cmd_yaw": 22.82713099999998,
          "cmd_pitch": 0
        },
        {
          "t": 1500,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 24.704240000000002,
          "real_pitch": 0,
          "cmd_yaw": 22.22713099999998,
          "cmd_pitch": 0
        },
        {
          "t": 1520,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 25.222820000000002,
          "real_pitch": 0,
          "cmd_yaw": 21.627130999999977,
          "cmd_pitch": 0
        },
        {
          "t": 1540,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 25.72934,
          "real_pitch": 0,
          "cmd_yaw": 21.027130999999976,
          "cmd_pitch": 0
        },
        {
          "t": 1560,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 26.2238,
          "real_pitch": 0,
          "cmd_yaw": 20.427130999999974,
          "cmd_pitch": 0
        },
        {
          "t": 1580,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 26.706870000000002,
          "real_pitch": 0,
          "cmd_yaw": 19.827130999999973,
          "cmd_pitch": 0
        },
        {
          "t": 1600,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 27.17922,
          "real_pitch": 0,
          "cmd_yaw": 19.22713099999997,
          "cmd_pitch": 0
        },
        {
          "t": 1620,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 27.63951,
          "real_pitch": 0,
          "cmd_yaw": 18.62713099999997,
          "cmd_pitch": 0
        },
        {
          "t": 1640,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 28.089080000000003,
          "real_pitch": 0,
          "cmd_yaw": 18.02713099999997,
          "cmd_pitch": 0
        },
        {
          "t": 1660,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 28.526590000000002,
          "real_pitch": 0,
          "cmd_yaw": 17.427130999999967,
          "cmd_pitch": 0
        },
        {
          "t": 1680,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 28.95204,
          "real_pitch": 0,
          "cmd_yaw": 16.827130999999966,
          "cmd_pitch": 0
        },
        {
          "t": 1700,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 29.3661,
          "real_pitch": 0,
          "cmd_yaw": 16.227130999999968,
          "cmd_pitch": 0
        },
        {
          "t": 1720,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 29.7681,
          "real_pitch": 0,
          "cmd_yaw": 15.627130999999968,
          "cmd_pitch": 0
        },
        {
          "t": 1740,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.15737,
          "real_pitch": 0,
          "cmd_yaw": 15.027130999999969,
          "cmd_pitch": 0
        },
        {
          "t": 1760,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.534580000000002,
          "real_pitch": 0,
          "cmd_yaw": 14.427130999999969,
          "cmd_pitch": 0
        },
        {
          "t": 1780,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.89973,
          "real_pitch": 0,
          "cmd_yaw": 13.82713099999997,
          "cmd_pitch": 0
        },
        {
          "t": 1800,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 31.25282,
          "real_pitch": 0,
          "cmd_yaw": 13.22713099999997,
          "cmd_pitch": 0
        },
        {
          "t": 1820,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 31.59385,
          "real_pitch": 0,
          "cmd_yaw": 12.62713099999997,
          "cmd_pitch": 0
        },
        {
          "t": 1840,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 31.92349,
          "real_pitch": 0,
          "cmd_yaw": 12.02713099999997,
          "cmd_pitch": 0
        },
        {
          "t": 1860,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 32.2404,
          "real_pitch": 0,
          "cmd_yaw": 11.42713099999997,
          "cmd_pitch": 0
        },
        {
          "t": 1880,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 32.54592,
          "real_pitch": 0,
          "cmd_yaw": 10.827130999999971,
          "cmd_pitch": 0
        },
        {
          "t": 1900,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 32.83938,
          "real_pitch": 0,
          "cmd_yaw": 10.227130999999972,
          "cmd_pitch": 0
        },
        {
          "t": 1920,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 33.12078,
          "real_pitch": 0,
          "cmd_yaw": 9.627130999999972,
          "cmd_pitch": 0
        },
        {
          "t": 1940,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 33.39012,
          "real_pitch": 0,
          "cmd_yaw": 9.027130999999972,
          "cmd_pitch": 0
        },
        {
          "t": 1960,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 33.647400000000005,
          "real_pitch": 0,
          "cmd_yaw": 8.427130999999973,
          "cmd_pitch": 0
        },
        {
          "t": 1980,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 33.89329,
          "real_pitch": 0,
          "cmd_yaw": 7.827130999999973,
          "cmd_pitch": 0
        },
        {
          "t": 2000,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 34.12645,
          "real_pitch": 0,
          "cmd_yaw": 7.227130999999973,
          "cmd_pitch": 0
        },
        {
          "t": 2020,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 34.34755,
          "real_pitch": 0,
          "cmd_yaw": 6.627130999999974,
          "cmd_pitch": 0
        },
        {
          "t": 2040,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 34.55726,
          "real_pitch": 0,
          "cmd_yaw": 6.027130999999974,
          "cmd_pitch": 0
        },
        {
          "t": 2060,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 34.75424,
          "real_pitch": 0,
          "cmd_yaw": 5.427130999999974,
          "cmd_pitch": 0
        },
        {
          "t": 2080,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 34.93983,
          "real_pitch": 0,
          "cmd_yaw": 4.827130999999975,
          "cmd_pitch": 0
        },
        {
          "t": 2100,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 35.11336,
          "real_pitch": 0,
          "cmd_yaw": 4.227130999999974,
          "cmd_pitch": 0
        },
        {
          "t": 2120,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 35.27483,
          "real_pitch": 0,
          "cmd_yaw": 3.627130999999974,
          "cmd_pitch": 0
        },
        {
          "t": 2140,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 35.42357,
          "real_pitch": 0,
          "cmd_yaw": 3.027130999999974,
          "cmd_pitch": 0
        },
        {
          "t": 2160,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 35.56159,
          "real_pitch": 0,
          "cmd_yaw": 2.427130999999974,
          "cmd_pitch": 0
        },
        {
          "t": 2180,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 35.68688,
          "real_pitch": 0,
          "cmd_yaw": 1.8271309999999739,
          "cmd_pitch": 0
        },
        {
          "t": 2200,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 35.800110000000004,
          "real_pitch": 0,
          "cmd_yaw": 1.227130999999974,
          "cmd_pitch": 0
        },
        {
          "t": 2220,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 35.90128,
          "real_pitch": 0,
          "cmd_yaw": 0.627130999999974,
          "cmd_pitch": 0
        },
        {
          "t": 2240,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 35.991060000000004,
          "real_pitch": 0,
          "cmd_yaw": 0.027130999999974037,
          "cmd_pitch": 0
        },
        {
          "t": 2260,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 36.068110000000004,
          "real_pitch": 0,
          "cmd_yaw": -0.5728690000000259,
          "cmd_pitch": 0
        },
        {
          "t": 2280,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 36.13377,
          "real_pitch": 0,
          "cmd_yaw": -1.1728690000000261,
          "cmd_pitch": 0
        },
        {
          "t": 2300,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 36.1867,
          "real_pitch": 0,
          "cmd_yaw": -1.7728690000000262,
          "cmd_pitch": 0
        },
        {
          "t": 2320,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 36.22824,
          "real_pitch": 0,
          "cmd_yaw": -2.3728690000000263,
          "cmd_pitch": 0
        },
        {
          "t": 2340,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 36.25772,
          "real_pitch": 0,
          "cmd_yaw": -2.9728690000000264,
          "cmd_pitch": 0
        },
        {
          "t": 2360,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 36.27514,
          "real_pitch": 0,
          "cmd_yaw": -3.572869000000026,
          "cmd_pitch": 0
        },
        {
          "t": 2380,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 36.2805,
          "real_pitch": 0,
          "cmd_yaw": -4.172869000000025,
          "cmd_pitch": 0
        },
        {
          "t": 2400,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 36.2738,
          "real_pitch": 0,
          "cmd_yaw": -4.772869000000025,
          "cmd_pitch": 0
        },
        {
          "t": 2420,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 36.25504,
          "real_pitch": 0,
          "cmd_yaw": -5.3728690000000245,
          "cmd_pitch": 0
        },
        {
          "t": 2440,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 36.22422,
          "real_pitch": 0,
          "cmd_yaw": -5.972869000000024,
          "cmd_pitch": 0
        },
        {
          "t": 2460,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 36.18201,
          "real_pitch": 0,
          "cmd_yaw": -6.572869000000024,
          "cmd_pitch": 0
        },
        {
          "t": 2480,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 36.12707,
          "real_pitch": 0,
          "cmd_yaw": -7.1728690000000235,
          "cmd_pitch": 0
        },
        {
          "t": 2500,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 36.06074,
          "real_pitch": 0,
          "cmd_yaw": -7.772869000000023,
          "cmd_pitch": 0
        },
        {
          "t": 2520,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 35.982350000000004,
          "real_pitch": 0,
          "cmd_yaw": -8.372869000000023,
          "cmd_pitch": 0
        },
        {
          "t": 2540,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 35.89123,
          "real_pitch": 0,
          "cmd_yaw": -8.972869000000022,
          "cmd_pitch": 0
        },
        {
          "t": 2560,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 35.78872,
          "real_pitch": 0,
          "cmd_yaw": -9.572869000000022,
          "cmd_pitch": 0
        },
        {
          "t": 2580,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 35.674150000000004,
          "real_pitch": 0,
          "cmd_yaw": -10.172869000000022,
          "cmd_pitch": 0
        },
        {
          "t": 2600,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 35.54752,
          "real_pitch": 0,
          "cmd_yaw": -10.033749000000048,
          "cmd_pitch": 0
        },
        {
          "t": 2620,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 35.40883,
          "real_pitch": 0,
          "cmd_yaw": -9.708128999999962,
          "cmd_pitch": 0
        },
        {
          "t": 2640,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 35.25808,
          "real_pitch": 0,
          "cmd_yaw": -9.358389000000022,
          "cmd_pitch": 0
        },
        {
          "t": 2660,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 35.09594,
          "real_pitch": 0,
          "cmd_yaw": -8.984528999999986,
          "cmd_pitch": 0
        },
        {
          "t": 2680,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 34.92107,
          "real_pitch": 0,
          "cmd_yaw": -8.591908999999992,
          "cmd_pitch": 0
        },
        {
          "t": 2700,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 34.73481,
          "real_pitch": 0,
          "cmd_yaw": -8.165789000000009,
          "cmd_pitch": 0
        },
        {
          "t": 2720,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 34.53984,
          "real_pitch": 0,
          "cmd_yaw": -7.724929000000023,
          "cmd_pitch": 0
        },
        {
          "t": 2740,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 34.3375,
          "real_pitch": 0,
          "cmd_yaw": -7.282728999999966,
          "cmd_pitch": 0
        },
        {
          "t": 2760,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 34.13248,
          "real_pitch": 0,
          "cmd_yaw": -6.833829,
          "cmd_pitch": 0
        },
        {
          "t": 2780,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 33.92813,
          "real_pitch": 0,
          "cmd_yaw": -6.4077090000000165,
          "cmd_pitch": 0
        },
        {
          "t": 2800,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 33.72847,
          "real_pitch": 0,
          "cmd_yaw": -6.0030290000000175,
          "cmd_pitch": 0
        },
        {
          "t": 2820,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 33.53484,
          "real_pitch": 0,
          "cmd_yaw": -5.631848999999994,
          "cmd_pitch": 0
        },
        {
          "t": 2840,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 33.350590000000004,
          "real_pitch": 0,
          "cmd_yaw": -5.280769000000012,
          "cmd_pitch": 0
        },
        {
          "t": 2860,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 33.17438,
          "real_pitch": 0,
          "cmd_yaw": -4.968549000000015,
          "cmd_pitch": 0
        },
        {
          "t": 2880,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 33.00822,
          "real_pitch": 0,
          "cmd_yaw": -4.6643689999999705,
          "cmd_pitch": 0
        },
        {
          "t": 2900,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 32.850770000000004,
          "real_pitch": 0,
          "cmd_yaw": -4.392349000000015,
          "cmd_pitch": 0
        },
        {
          "t": 2920,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 32.70136,
          "real_pitch": 0,
          "cmd_yaw": -4.129709000000025,
          "cmd_pitch": 0
        },
        {
          "t": 2940,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 32.55999,
          "real_pitch": 0,
          "cmd_yaw": -3.8791289999999834,
          "cmd_pitch": 0
        },
        {
          "t": 2960,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 32.42599,
          "real_pitch": 0,
          "cmd_yaw": -3.6446289999999864,
          "cmd_pitch": 0
        },
        {
          "t": 2980,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 32.29802,
          "real_pitch": 0,
          "cmd_yaw": -3.4208489999999956,
          "cmd_pitch": 0
        },
        {
          "t": 3000,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 32.17608,
          "real_pitch": 0,
          "cmd_yaw": -3.201089000000016,
          "cmd_pitch": 0
        },
        {
          "t": 3020,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 32.06084,
          "real_pitch": 0,
          "cmd_yaw": -2.993388999999985,
          "cmd_pitch": 0
        },
        {
          "t": 3040,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 31.950960000000002,
          "real_pitch": 0,
          "cmd_yaw": -2.803108999999998,
          "cmd_pitch": 0
        },
        {
          "t": 3060,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 31.84711,
          "real_pitch": 0,
          "cmd_yaw": -2.615509000000023,
          "cmd_pitch": 0
        },
        {
          "t": 3080,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 31.74795,
          "real_pitch": 0,
          "cmd_yaw": -2.4439889999999935,
          "cmd_pitch": 0
        },
        {
          "t": 3100,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 31.65482,
          "real_pitch": 0,
          "cmd_yaw": -2.2738089999999915,
          "cmd_pitch": 0
        },
        {
          "t": 3120,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 31.566380000000002,
          "real_pitch": 0,
          "cmd_yaw": -2.12372900000001,
          "cmd_pitch": 0
        },
        {
          "t": 3140,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 31.48263,
          "real_pitch": 0,
          "cmd_yaw": -1.9749890000000137,
          "cmd_pitch": 0
        },
        {
          "t": 3160,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 31.403570000000002,
          "real_pitch": 0,
          "cmd_yaw": -1.8356289999999889,
          "cmd_pitch": 0
        },
        {
          "t": 3180,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 31.32853,
          "real_pitch": 0,
          "cmd_yaw": -1.705649000000014,
          "cmd_pitch": 0
        },
        {
          "t": 3200,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 31.25751,
          "real_pitch": 0,
          "cmd_yaw": -1.5796889999999935,
          "cmd_pitch": 0
        },
        {
          "t": 3220,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 31.19051,
          "real_pitch": 0,
          "cmd_yaw": -1.4617689999999954,
          "cmd_pitch": 0
        },
        {
          "t": 3240,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 31.12686,
          "real_pitch": 0,
          "cmd_yaw": -1.3518889999999986,
          "cmd_pitch": 0
        },
        {
          "t": 3260,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 31.066560000000003,
          "real_pitch": 0,
          "cmd_yaw": -1.2446890000000068,
          "cmd_pitch": 0
        },
        {
          "t": 3280,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 31.009610000000002,
          "real_pitch": 0,
          "cmd_yaw": -1.1441890000000172,
          "cmd_pitch": 0
        },
        {
          "t": 3300,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.956010000000003,
          "real_pitch": 0,
          "cmd_yaw": -1.0503890000000013,
          "cmd_pitch": 0
        },
        {
          "t": 3320,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.904420000000002,
          "real_pitch": 0,
          "cmd_yaw": -0.9632890000000088,
          "cmd_pitch": 0
        },
        {
          "t": 3340,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.856180000000002,
          "real_pitch": 0,
          "cmd_yaw": -0.8721689999999981,
          "cmd_pitch": 0
        },
        {
          "t": 3360,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.81062,
          "real_pitch": 0,
          "cmd_yaw": -0.7957890000000049,
          "cmd_pitch": 0
        },
        {
          "t": 3380,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.76707,
          "real_pitch": 0,
          "cmd_yaw": -0.7207489999999893,
          "cmd_pitch": 0
        },
        {
          "t": 3400,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.726200000000002,
          "real_pitch": 0,
          "cmd_yaw": -0.6457090000000022,
          "cmd_pitch": 0
        },
        {
          "t": 3420,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.687340000000003,
          "real_pitch": 0,
          "cmd_yaw": -0.5800490000000152,
          "cmd_pitch": 0
        },
        {
          "t": 3440,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.65049,
          "real_pitch": 0,
          "cmd_yaw": -0.514389000000007,
          "cmd_pitch": 0
        },
        {
          "t": 3460,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.615650000000002,
          "real_pitch": 0,
          "cmd_yaw": -0.45274899999999574,
          "cmd_pitch": 0
        },
        {
          "t": 3480,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.58282,
          "real_pitch": 0,
          "cmd_yaw": -0.39512900000000994,
          "cmd_pitch": 0
        },
        {
          "t": 3500,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.552,
          "real_pitch": 0,
          "cmd_yaw": -0.34152899999999986,
          "cmd_pitch": 0
        },
        {
          "t": 3520,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.52252,
          "real_pitch": 0,
          "cmd_yaw": -0.2919489999999868,
          "cmd_pitch": 0
        },
        {
          "t": 3540,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.49438,
          "real_pitch": 0,
          "cmd_yaw": -0.24102900000000316,
          "cmd_pitch": 0
        },
        {
          "t": 3560,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.46825,
          "real_pitch": 0,
          "cmd_yaw": -0.1927889999999962,
          "cmd_pitch": 0
        },
        {
          "t": 3580,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.442790000000002,
          "real_pitch": 0,
          "cmd_yaw": -0.15258900000001174,
          "cmd_pitch": 0
        },
        {
          "t": 3600,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.419340000000002,
          "real_pitch": 0,
          "cmd_yaw": -0.10568900000001091,
          "cmd_pitch": 0
        },
        {
          "t": 3620,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.39723,
          "real_pitch": 0,
          "cmd_yaw": -0.07084900000000116,
          "cmd_pitch": 0
        },
        {
          "t": 3640,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.375790000000002,
          "real_pitch": 0,
          "cmd_yaw": -0.0346689999999924,
          "cmd_pitch": 0
        },
        {
          "t": 3660,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.355690000000003,
          "real_pitch": 0,
          "cmd_yaw": 0.004190999999985956,
          "cmd_pitch": 0
        },
        {
          "t": 3680,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.336930000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.036350999999990585,
          "cmd_pitch": 0
        },
        {
          "t": 3700,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.31884,
          "real_pitch": 0,
          "cmd_yaw": 0.0658309999999972,
          "cmd_pitch": 0
        },
        {
          "t": 3720,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.30142,
          "real_pitch": 0,
          "cmd_yaw": 0.09799100000000183,
          "cmd_pitch": 0
        },
        {
          "t": 3740,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.28534,
          "real_pitch": 0,
          "cmd_yaw": 0.12881100000000745,
          "cmd_pitch": 0
        },
        {
          "t": 3760,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.269930000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.1529309999999896,
          "cmd_pitch": 0
        },
        {
          "t": 3780,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.255860000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.1797309999999911,
          "cmd_pitch": 0
        },
        {
          "t": 3800,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.24179,
          "real_pitch": 0,
          "cmd_yaw": 0.19983099999999754,
          "cmd_pitch": 0
        },
        {
          "t": 3820,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.22906,
          "real_pitch": 0,
          "cmd_yaw": 0.22797099999999804,
          "cmd_pitch": 0
        },
        {
          "t": 3840,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.217000000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.24539100000000647,
          "cmd_pitch": 0
        },
        {
          "t": 3860,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.20561,
          "real_pitch": 0,
          "cmd_yaw": 0.2654909999999845,
          "cmd_pitch": 0
        },
        {
          "t": 3880,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.19422,
          "real_pitch": 0,
          "cmd_yaw": 0.28425100000001324,
          "cmd_pitch": 0
        },
        {
          "t": 3900,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.18417,
          "real_pitch": 0,
          "cmd_yaw": 0.3070309999999893,
          "cmd_pitch": 0
        },
        {
          "t": 3920,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.174120000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.3190909999999946,
          "cmd_pitch": 0
        },
        {
          "t": 3940,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.164740000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.3391909999999939,
          "cmd_pitch": 0
        },
        {
          "t": 3960,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.15603,
          "real_pitch": 0,
          "cmd_yaw": 0.3539309999999972,
          "cmd_pitch": 0
        },
        {
          "t": 3980,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.14799,
          "real_pitch": 0,
          "cmd_yaw": 0.3673310000000015,
          "cmd_pitch": 0
        },
        {
          "t": 4000,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.139950000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.3793910000000068,
          "cmd_pitch": 0
        },
        {
          "t": 4020,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.13258,
          "real_pitch": 0,
          "cmd_yaw": 0.3954709999999807,
          "cmd_pitch": 0
        },
        {
          "t": 4040,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.125210000000003,
          "real_pitch": 0,
          "cmd_yaw": 0.4061910000000083,
          "cmd_pitch": 0
        },
        {
          "t": 4060,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.11851,
          "real_pitch": 0,
          "cmd_yaw": 0.4209309999999832,
          "cmd_pitch": 0
        },
        {
          "t": 4080,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.11248,
          "real_pitch": 0,
          "cmd_yaw": 0.43031100000001177,
          "cmd_pitch": 0
        },
        {
          "t": 4100,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.106450000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.4383509999999916,
          "cmd_pitch": 0
        },
        {
          "t": 4120,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.10042,
          "real_pitch": 0,
          "cmd_yaw": 0.4504109999999898,
          "cmd_pitch": 0
        },
        {
          "t": 4140,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.09506,
          "real_pitch": 0,
          "cmd_yaw": 0.4624710000000164,
          "cmd_pitch": 0
        },
        {
          "t": 4160,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.0897,
          "real_pitch": 0,
          "cmd_yaw": 0.46917099999999723,
          "cmd_pitch": 0
        },
        {
          "t": 4180,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.08501,
          "real_pitch": 0,
          "cmd_yaw": 0.4798909999999964,
          "cmd_pitch": 0
        },
        {
          "t": 4200,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.08032,
          "real_pitch": 0,
          "cmd_yaw": 0.48525099999999954,
          "cmd_pitch": 0
        },
        {
          "t": 4220,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.0763,
          "real_pitch": 0,
          "cmd_yaw": 0.4946309999999997,
          "cmd_pitch": 0
        },
        {
          "t": 4240,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.072280000000003,
          "real_pitch": 0,
          "cmd_yaw": 0.49865100000000384,
          "cmd_pitch": 0
        },
        {
          "t": 4260,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.068260000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.5066909999999766,
          "cmd_pitch": 0
        },
        {
          "t": 4280,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.06491,
          "real_pitch": 0,
          "cmd_yaw": 0.514730999999999,
          "cmd_pitch": 0
        },
        {
          "t": 4300,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.06156,
          "real_pitch": 0,
          "cmd_yaw": 0.5174110000000042,
          "cmd_pitch": 0
        },
        {
          "t": 4320,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.058210000000003,
          "real_pitch": 0,
          "cmd_yaw": 0.5241110000000063,
          "cmd_pitch": 0
        },
        {
          "t": 4340,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.05486,
          "real_pitch": 0,
          "cmd_yaw": 0.53081099999998,
          "cmd_pitch": 0
        },
        {
          "t": 4360,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.05218,
          "real_pitch": 0,
          "cmd_yaw": 0.5375110000000035,
          "cmd_pitch": 0
        },
        {
          "t": 4380,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.049500000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.5388510000000096,
          "cmd_pitch": 0
        },
        {
          "t": 4400,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.04682,
          "real_pitch": 0,
          "cmd_yaw": 0.5442109999999843,
          "cmd_pitch": 0
        },
        {
          "t": 4420,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.044140000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.5495710000000088,
          "cmd_pitch": 0
        },
        {
          "t": 4440,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.04146,
          "real_pitch": 0,
          "cmd_yaw": 0.5549309999999835,
          "cmd_pitch": 0
        },
        {
          "t": 4460,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.039450000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.560291000000008,
          "cmd_pitch": 0
        },
        {
          "t": 4480,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.03744,
          "real_pitch": 0,
          "cmd_yaw": 0.5602909999999867,
          "cmd_pitch": 0
        },
        {
          "t": 4500,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.03543,
          "real_pitch": 0,
          "cmd_yaw": 0.5643110000000121,
          "cmd_pitch": 0
        },
        {
          "t": 4520,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.03342,
          "real_pitch": 0,
          "cmd_yaw": 0.5683309999999878,
          "cmd_pitch": 0
        },
        {
          "t": 4540,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.03141,
          "real_pitch": 0,
          "cmd_yaw": 0.5723510000000133,
          "cmd_pitch": 0
        },
        {
          "t": 4560,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.030070000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.576370999999989,
          "cmd_pitch": 0
        },
        {
          "t": 4580,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.02806,
          "real_pitch": 0,
          "cmd_yaw": 0.57503099999999,
          "cmd_pitch": 0
        },
        {
          "t": 4600,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.02672,
          "real_pitch": 0,
          "cmd_yaw": 0.5830710000000124,
          "cmd_pitch": 0
        },
        {
          "t": 4620,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.025380000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.5817309999999921,
          "cmd_pitch": 0
        },
        {
          "t": 4640,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.02404,
          "real_pitch": 0,
          "cmd_yaw": 0.5844109999999901,
          "cmd_pitch": 0
        },
        {
          "t": 4660,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.0227,
          "real_pitch": 0,
          "cmd_yaw": 0.5870910000000166,
          "cmd_pitch": 0
        },
        {
          "t": 4680,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.02136,
          "real_pitch": 0,
          "cmd_yaw": 0.5897709999999933,
          "cmd_pitch": 0
        },
        {
          "t": 4700,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.020690000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.5924509999999913,
          "cmd_pitch": 0
        },
        {
          "t": 4720,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.01935,
          "real_pitch": 0,
          "cmd_yaw": 0.5897709999999933,
          "cmd_pitch": 0
        },
        {
          "t": 4740,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.01801,
          "real_pitch": 0,
          "cmd_yaw": 0.5964710000000167,
          "cmd_pitch": 0
        },
        {
          "t": 4760,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.01734,
          "real_pitch": 0,
          "cmd_yaw": 0.5991509999999934,
          "cmd_pitch": 0
        },
        {
          "t": 4780,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.01667,
          "real_pitch": 0,
          "cmd_yaw": 0.5964709999999954,
          "cmd_pitch": 0
        },
        {
          "t": 4800,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.015330000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.5978109999999944,
          "cmd_pitch": 0
        },
        {
          "t": 4820,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.014660000000003,
          "real_pitch": 0,
          "cmd_yaw": 0.6045109999999895,
          "cmd_pitch": 0
        },
        {
          "t": 4840,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.01399,
          "real_pitch": 0,
          "cmd_yaw": 0.6018309999999915,
          "cmd_pitch": 0
        },
        {
          "t": 4860,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.01332,
          "real_pitch": 0,
          "cmd_yaw": 0.6031710000000189,
          "cmd_pitch": 0
        },
        {
          "t": 4880,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.01265,
          "real_pitch": 0,
          "cmd_yaw": 0.6045109999999966,
          "cmd_pitch": 0
        },
        {
          "t": 4900,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.01198,
          "real_pitch": 0,
          "cmd_yaw": 0.6058509999999956,
          "cmd_pitch": 0
        },
        {
          "t": 4920,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.01131,
          "real_pitch": 0,
          "cmd_yaw": 0.6071909999999946,
          "cmd_pitch": 0
        },
        {
          "t": 4940,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.010640000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.6085309999999936,
          "cmd_pitch": 0
        },
        {
          "t": 4960,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.009970000000003,
          "real_pitch": 0,
          "cmd_yaw": 0.6098709999999926,
          "cmd_pitch": 0
        },
        {
          "t": 4980,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.0093,
          "real_pitch": 0,
          "cmd_yaw": 0.6112109999999916,
          "cmd_pitch": 0
        },
        {
          "t": 5000,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.0093,
          "real_pitch": 0,
          "cmd_yaw": 0.612551000000019,
          "cmd_pitch": 0
        },
        {
          "t": 5020,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.00863,
          "real_pitch": 0,
          "cmd_yaw": 0.6085310000000007,
          "cmd_pitch": 0
        },
        {
          "t": 5040,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.00796,
          "real_pitch": 0,
          "cmd_yaw": 0.6138909999999967,
          "cmd_pitch": 0
        },
        {
          "t": 5060,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.00729,
          "real_pitch": 0,
          "cmd_yaw": 0.6152309999999958,
          "cmd_pitch": 0
        },
        {
          "t": 5080,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.00729,
          "real_pitch": 0,
          "cmd_yaw": 0.6165709999999948,
          "cmd_pitch": 0
        },
        {
          "t": 5100,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.00662,
          "real_pitch": 0,
          "cmd_yaw": 0.6125509999999977,
          "cmd_pitch": 0
        },
        {
          "t": 5120,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.00662,
          "real_pitch": 0,
          "cmd_yaw": 0.6179109999999938,
          "cmd_pitch": 0
        },
        {
          "t": 5140,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.005950000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.6138909999999967,
          "cmd_pitch": 0
        },
        {
          "t": 5160,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.005950000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.6192509999999928,
          "cmd_pitch": 0
        },
        {
          "t": 5180,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.005280000000003,
          "real_pitch": 0,
          "cmd_yaw": 0.6152309999999958,
          "cmd_pitch": 0
        },
        {
          "t": 5200,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.005280000000003,
          "real_pitch": 0,
          "cmd_yaw": 0.6205909999999918,
          "cmd_pitch": 0
        },
        {
          "t": 5220,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.00461,
          "real_pitch": 0,
          "cmd_yaw": 0.6165709999999948,
          "cmd_pitch": 0
        },
        {
          "t": 5240,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.00461,
          "real_pitch": 0,
          "cmd_yaw": 0.6219310000000192,
          "cmd_pitch": 0
        },
        {
          "t": 5260,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.00461,
          "real_pitch": 0,
          "cmd_yaw": 0.6179110000000009,
          "cmd_pitch": 0
        },
        {
          "t": 5280,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.00394,
          "real_pitch": 0,
          "cmd_yaw": 0.6179110000000009,
          "cmd_pitch": 0
        },
        {
          "t": 5300,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.00394,
          "real_pitch": 0,
          "cmd_yaw": 0.6232709999999969,
          "cmd_pitch": 0
        },
        {
          "t": 5320,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.00394,
          "real_pitch": 0,
          "cmd_yaw": 0.6192509999999999,
          "cmd_pitch": 0
        },
        {
          "t": 5340,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.00327,
          "real_pitch": 0,
          "cmd_yaw": 0.6192509999999999,
          "cmd_pitch": 0
        },
        {
          "t": 5360,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.00327,
          "real_pitch": 0,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": 0
        },
        {
          "t": 5380,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.00327,
          "real_pitch": 0,
          "cmd_yaw": 0.6205909999999989,
          "cmd_pitch": 0
        },
        {
          "t": 5400,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.00327,
          "real_pitch": 0,
          "cmd_yaw": 0.6205909999999989,
          "cmd_pitch": 0
        },
        {
          "t": 5420,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.0026,
          "real_pitch": 0,
          "cmd_yaw": 0.6205909999999989,
          "cmd_pitch": 0
        },
        {
          "t": 5440,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.0026,
          "real_pitch": 0,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": 0
        },
        {
          "t": 5460,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.0026,
          "real_pitch": 0,
          "cmd_yaw": 0.6219309999999979,
          "cmd_pitch": 0
        },
        {
          "t": 5480,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.0026,
          "real_pitch": 0,
          "cmd_yaw": 0.6219309999999979,
          "cmd_pitch": 0
        },
        {
          "t": 5500,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.0026,
          "real_pitch": 0,
          "cmd_yaw": 0.6219309999999979,
          "cmd_pitch": 0
        },
        {
          "t": 5520,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.00193,
          "real_pitch": 0,
          "cmd_yaw": 0.6219309999999979,
          "cmd_pitch": 0
        },
        {
          "t": 5540,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.00193,
          "real_pitch": 0,
          "cmd_yaw": 0.6272909999999939,
          "cmd_pitch": 0
        },
        {
          "t": 5560,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.00193,
          "real_pitch": 0,
          "cmd_yaw": 0.6232709999999969,
          "cmd_pitch": 0
        },
        {
          "t": 5580,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.00193,
          "real_pitch": 0,
          "cmd_yaw": 0.6232709999999969,
          "cmd_pitch": 0
        },
        {
          "t": 5600,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.00193,
          "real_pitch": 0,
          "cmd_yaw": 0.6232709999999969,
          "cmd_pitch": 0
        },
        {
          "t": 5620,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.00193,
          "real_pitch": 0,
          "cmd_yaw": 0.6232709999999969,
          "cmd_pitch": 0
        },
        {
          "t": 5640,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.001260000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.6232709999999969,
          "cmd_pitch": 0
        },
        {
          "t": 5660,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.001260000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.628630999999993,
          "cmd_pitch": 0
        },
        {
          "t": 5680,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.001260000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": 0
        },
        {
          "t": 5700,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.001260000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": 0
        },
        {
          "t": 5720,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.001260000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": 0
        },
        {
          "t": 5740,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.001260000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": 0
        },
        {
          "t": 5760,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.001260000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": 0
        },
        {
          "t": 5780,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.001260000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": 0
        },
        {
          "t": 5800,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.001260000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": 0
        },
        {
          "t": 5820,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.001260000000002,
          "real_pitch": 0,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": 0
        },
        {
          "t": 5840,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.000590000000003,
          "real_pitch": 0,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": 0
        },
        {
          "t": 5860,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.000590000000003,
          "real_pitch": 0,
          "cmd_yaw": 0.629970999999992,
          "cmd_pitch": 0
        },
        {
          "t": 5880,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.000590000000003,
          "real_pitch": 0,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": 0
        },
        {
          "t": 5900,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.000590000000003,
          "real_pitch": 0,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": 0
        },
        {
          "t": 5920,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.000590000000003,
          "real_pitch": 0,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": 0
        },
        {
          "t": 5940,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.000590000000003,
          "real_pitch": 0,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": 0
        },
        {
          "t": 5960,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.000590000000003,
          "real_pitch": 0,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": 0
        },
        {
          "t": 5980,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.000590000000003,
          "real_pitch": 0,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": 0
        },
        {
          "t": 6000,
          "expected_yaw": 30,
          "expected_pitch": 0,
          "real_yaw": 30.000590000000003,
          "real_pitch": 0,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": 0
        }
      ]
    },
    {
      "id": "d50_axis_current",
      "name": "50° одна ось Z · текущий ff",
      "cfg": {
        "stepDeg": 50,
        "diagonal": false,
        "controlLaw": "ff",
        "durationMs": 6000
      },
      "notes": "Текущий закон (production-совместимый ff), калиброванные константы.",
      "metrics": {
        "overshootX": 0,
        "overshootZ": 6.24717,
        "finalErrX": 0,
        "finalErrZ": -0.00344,
        "cmdFlip": 0,
        "TV": 0,
        "maxDeviationFromLine": 0,
        "deviationAtMs": 0,
        "numberOfZSignChanges": 2,
        "settleMs": 4500,
        "T_phys": 1997.666667
      },
      "theory": {
        "T_min": 1997.666667,
        "T_move": 1816.666667,
        "deadTimeMs": 181,
        "regime": "trapezoid",
        "a_eff": 200,
        "platform": "rk3588_mali"
      },
      "samples": [
        {
          "t": 0,
          "expected_yaw": 0,
          "expected_pitch": 0,
          "real_yaw": -0.01273,
          "real_pitch": 0,
          "cmd_yaw": 0.627131,
          "cmd_pitch": 0
        },
        {
          "t": 20,
          "expected_yaw": 0.04,
          "expected_pitch": 0,
          "real_yaw": -0.02479,
          "real_pitch": 0,
          "cmd_yaw": 1.0489709999999999,
          "cmd_pitch": 0
        },
        {
          "t": 40,
          "expected_yaw": 0.16,
          "expected_pitch": 0,
          "real_yaw": -0.03752,
          "real_pitch": 0,
          "cmd_yaw": 1.648971,
          "cmd_pitch": 0
        },
        {
          "t": 60,
          "expected_yaw": 0.36,
          "expected_pitch": 0,
          "real_yaw": -0.05025,
          "real_pitch": 0,
          "cmd_yaw": 2.248971,
          "cmd_pitch": 0
        },
        {
          "t": 80,
          "expected_yaw": 0.64,
          "expected_pitch": 0,
          "real_yaw": -0.06298000000000001,
          "real_pitch": 0,
          "cmd_yaw": 2.848971,
          "cmd_pitch": 0
        },
        {
          "t": 100,
          "expected_yaw": 1,
          "expected_pitch": 0,
          "real_yaw": -0.07437,
          "real_pitch": 0,
          "cmd_yaw": 3.4489710000000002,
          "cmd_pitch": 0
        },
        {
          "t": 120,
          "expected_yaw": 1.44,
          "expected_pitch": 0,
          "real_yaw": -0.08509,
          "real_pitch": 0,
          "cmd_yaw": 4.048971000000001,
          "cmd_pitch": 0
        },
        {
          "t": 140,
          "expected_yaw": 1.9600000000000004,
          "expected_pitch": 0,
          "real_yaw": -0.09179,
          "real_pitch": 0,
          "cmd_yaw": 4.648971,
          "cmd_pitch": 0
        },
        {
          "t": 160,
          "expected_yaw": 2.5500000000000003,
          "expected_pitch": 0,
          "real_yaw": -0.09246,
          "real_pitch": 0,
          "cmd_yaw": 5.248971,
          "cmd_pitch": 0
        },
        {
          "t": 180,
          "expected_yaw": 3.15,
          "expected_pitch": 0,
          "real_yaw": -0.08509,
          "real_pitch": 0,
          "cmd_yaw": 5.848971,
          "cmd_pitch": 0
        },
        {
          "t": 200,
          "expected_yaw": 3.7500000000000004,
          "expected_pitch": 0,
          "real_yaw": -0.06767000000000001,
          "real_pitch": 0,
          "cmd_yaw": 6.448970999999999,
          "cmd_pitch": 0
        },
        {
          "t": 220,
          "expected_yaw": 4.35,
          "expected_pitch": 0,
          "real_yaw": -0.03953,
          "real_pitch": 0,
          "cmd_yaw": 7.048970999999999,
          "cmd_pitch": 0
        },
        {
          "t": 240,
          "expected_yaw": 4.949999999999999,
          "expected_pitch": 0,
          "real_yaw": 0.00134,
          "real_pitch": 0,
          "cmd_yaw": 7.648970999999999,
          "cmd_pitch": 0
        },
        {
          "t": 260,
          "expected_yaw": 5.550000000000001,
          "expected_pitch": 0,
          "real_yaw": 0.05427,
          "real_pitch": 0,
          "cmd_yaw": 8.248970999999997,
          "cmd_pitch": 0
        },
        {
          "t": 280,
          "expected_yaw": 6.15,
          "expected_pitch": 0,
          "real_yaw": 0.11993000000000001,
          "real_pitch": 0,
          "cmd_yaw": 8.848970999999999,
          "cmd_pitch": 0
        },
        {
          "t": 300,
          "expected_yaw": 6.75,
          "expected_pitch": 0,
          "real_yaw": 0.19832,
          "real_pitch": 0,
          "cmd_yaw": 9.448970999999998,
          "cmd_pitch": 0
        },
        {
          "t": 320,
          "expected_yaw": 7.3500000000000005,
          "expected_pitch": 0,
          "real_yaw": 0.28743,
          "real_pitch": 0,
          "cmd_yaw": 10.048970999999998,
          "cmd_pitch": 0
        },
        {
          "t": 340,
          "expected_yaw": 7.950000000000001,
          "expected_pitch": 0,
          "real_yaw": 0.3886,
          "real_pitch": 0,
          "cmd_yaw": 10.648970999999998,
          "cmd_pitch": 0
        },
        {
          "t": 360,
          "expected_yaw": 8.55,
          "expected_pitch": 0,
          "real_yaw": 0.50116,
          "real_pitch": 0,
          "cmd_yaw": 11.248970999999997,
          "cmd_pitch": 0
        },
        {
          "t": 380,
          "expected_yaw": 9.15,
          "expected_pitch": 0,
          "real_yaw": 0.62511,
          "real_pitch": 0,
          "cmd_yaw": 11.848970999999997,
          "cmd_pitch": 0
        },
        {
          "t": 400,
          "expected_yaw": 9.75,
          "expected_pitch": 0,
          "real_yaw": 0.7604500000000001,
          "real_pitch": 0,
          "cmd_yaw": 12.448970999999997,
          "cmd_pitch": 0
        },
        {
          "t": 420,
          "expected_yaw": 10.350000000000001,
          "expected_pitch": 0,
          "real_yaw": 0.90718,
          "real_pitch": 0,
          "cmd_yaw": 13.048970999999996,
          "cmd_pitch": 0
        },
        {
          "t": 440,
          "expected_yaw": 10.950000000000001,
          "expected_pitch": 0,
          "real_yaw": 1.06597,
          "real_pitch": 0,
          "cmd_yaw": 13.648970999999996,
          "cmd_pitch": 0
        },
        {
          "t": 460,
          "expected_yaw": 11.55,
          "expected_pitch": 0,
          "real_yaw": 1.23682,
          "real_pitch": 0,
          "cmd_yaw": 14.248970999999996,
          "cmd_pitch": 0
        },
        {
          "t": 480,
          "expected_yaw": 12.149999999999999,
          "expected_pitch": 0,
          "real_yaw": 1.41906,
          "real_pitch": 0,
          "cmd_yaw": 14.848970999999995,
          "cmd_pitch": 0
        },
        {
          "t": 500,
          "expected_yaw": 12.75,
          "expected_pitch": 0,
          "real_yaw": 1.6147,
          "real_pitch": 0,
          "cmd_yaw": 15.448970999999995,
          "cmd_pitch": 0
        },
        {
          "t": 520,
          "expected_yaw": 13.35,
          "expected_pitch": 0,
          "real_yaw": 1.82173,
          "real_pitch": 0,
          "cmd_yaw": 16.048970999999995,
          "cmd_pitch": 0
        },
        {
          "t": 540,
          "expected_yaw": 13.950000000000001,
          "expected_pitch": 0,
          "real_yaw": 2.04082,
          "real_pitch": 0,
          "cmd_yaw": 16.648970999999992,
          "cmd_pitch": 0
        },
        {
          "t": 560,
          "expected_yaw": 14.55,
          "expected_pitch": 0,
          "real_yaw": 2.27197,
          "real_pitch": 0,
          "cmd_yaw": 17.248970999999994,
          "cmd_pitch": 0
        },
        {
          "t": 580,
          "expected_yaw": 15.149999999999999,
          "expected_pitch": 0,
          "real_yaw": 2.51518,
          "real_pitch": 0,
          "cmd_yaw": 17.848970999999995,
          "cmd_pitch": 0
        },
        {
          "t": 600,
          "expected_yaw": 15.749999999999998,
          "expected_pitch": 0,
          "real_yaw": 2.7704500000000003,
          "real_pitch": 0,
          "cmd_yaw": 18.448970999999997,
          "cmd_pitch": 0
        },
        {
          "t": 620,
          "expected_yaw": 16.35,
          "expected_pitch": 0,
          "real_yaw": 3.03778,
          "real_pitch": 0,
          "cmd_yaw": 19.048970999999998,
          "cmd_pitch": 0
        },
        {
          "t": 640,
          "expected_yaw": 16.95,
          "expected_pitch": 0,
          "real_yaw": 3.3165,
          "real_pitch": 0,
          "cmd_yaw": 19.648971,
          "cmd_pitch": 0
        },
        {
          "t": 660,
          "expected_yaw": 17.55,
          "expected_pitch": 0,
          "real_yaw": 3.60795,
          "real_pitch": 0,
          "cmd_yaw": 20.248971,
          "cmd_pitch": 0
        },
        {
          "t": 680,
          "expected_yaw": 18.15,
          "expected_pitch": 0,
          "real_yaw": 3.91079,
          "real_pitch": 0,
          "cmd_yaw": 20.848971000000002,
          "cmd_pitch": 0
        },
        {
          "t": 700,
          "expected_yaw": 18.749999999999996,
          "expected_pitch": 0,
          "real_yaw": 4.22569,
          "real_pitch": 0,
          "cmd_yaw": 21.448971000000004,
          "cmd_pitch": 0
        },
        {
          "t": 720,
          "expected_yaw": 19.349999999999998,
          "expected_pitch": 0,
          "real_yaw": 4.55265,
          "real_pitch": 0,
          "cmd_yaw": 22.048971000000005,
          "cmd_pitch": 0
        },
        {
          "t": 740,
          "expected_yaw": 19.95,
          "expected_pitch": 0,
          "real_yaw": 4.89167,
          "real_pitch": 0,
          "cmd_yaw": 22.648971000000007,
          "cmd_pitch": 0
        },
        {
          "t": 760,
          "expected_yaw": 20.55,
          "expected_pitch": 0,
          "real_yaw": 5.24275,
          "real_pitch": 0,
          "cmd_yaw": 23.248971000000008,
          "cmd_pitch": 0
        },
        {
          "t": 780,
          "expected_yaw": 21.15,
          "expected_pitch": 0,
          "real_yaw": 5.6058900000000005,
          "real_pitch": 0,
          "cmd_yaw": 23.84897100000001,
          "cmd_pitch": 0
        },
        {
          "t": 800,
          "expected_yaw": 21.75,
          "expected_pitch": 0,
          "real_yaw": 5.98109,
          "real_pitch": 0,
          "cmd_yaw": 24.44897100000001,
          "cmd_pitch": 0
        },
        {
          "t": 820,
          "expected_yaw": 22.349999999999998,
          "expected_pitch": 0,
          "real_yaw": 6.36835,
          "real_pitch": 0,
          "cmd_yaw": 25.048971000000012,
          "cmd_pitch": 0
        },
        {
          "t": 840,
          "expected_yaw": 22.95,
          "expected_pitch": 0,
          "real_yaw": 6.767,
          "real_pitch": 0,
          "cmd_yaw": 25.648971000000014,
          "cmd_pitch": 0
        },
        {
          "t": 860,
          "expected_yaw": 23.549999999999997,
          "expected_pitch": 0,
          "real_yaw": 7.178380000000001,
          "real_pitch": 0,
          "cmd_yaw": 26.248971000000015,
          "cmd_pitch": 0
        },
        {
          "t": 880,
          "expected_yaw": 24.15,
          "expected_pitch": 0,
          "real_yaw": 7.6011500000000005,
          "real_pitch": 0,
          "cmd_yaw": 26.848971000000017,
          "cmd_pitch": 0
        },
        {
          "t": 900,
          "expected_yaw": 24.75,
          "expected_pitch": 0,
          "real_yaw": 8.03665,
          "real_pitch": 0,
          "cmd_yaw": 27.448971000000018,
          "cmd_pitch": 0
        },
        {
          "t": 920,
          "expected_yaw": 25.35,
          "expected_pitch": 0,
          "real_yaw": 8.48354,
          "real_pitch": 0,
          "cmd_yaw": 28.04897100000002,
          "cmd_pitch": 0
        },
        {
          "t": 940,
          "expected_yaw": 25.95,
          "expected_pitch": 0,
          "real_yaw": 8.942490000000001,
          "real_pitch": 0,
          "cmd_yaw": 28.64897100000002,
          "cmd_pitch": 0
        },
        {
          "t": 960,
          "expected_yaw": 26.549999999999997,
          "expected_pitch": 0,
          "real_yaw": 9.4135,
          "real_pitch": 0,
          "cmd_yaw": 29.248971000000022,
          "cmd_pitch": 0
        },
        {
          "t": 980,
          "expected_yaw": 27.15,
          "expected_pitch": 0,
          "real_yaw": 9.89657,
          "real_pitch": 0,
          "cmd_yaw": 29.848971000000024,
          "cmd_pitch": 0
        },
        {
          "t": 1000,
          "expected_yaw": 27.75,
          "expected_pitch": 0,
          "real_yaw": 10.3917,
          "real_pitch": 0,
          "cmd_yaw": 30.448971000000025,
          "cmd_pitch": 0
        },
        {
          "t": 1020,
          "expected_yaw": 28.35,
          "expected_pitch": 0,
          "real_yaw": 10.89889,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1040,
          "expected_yaw": 28.95,
          "expected_pitch": 0,
          "real_yaw": 11.41747,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1060,
          "expected_yaw": 29.55,
          "expected_pitch": 0,
          "real_yaw": 11.948780000000001,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1080,
          "expected_yaw": 30.150000000000002,
          "expected_pitch": 0,
          "real_yaw": 12.49215,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1100,
          "expected_yaw": 30.750000000000004,
          "expected_pitch": 0,
          "real_yaw": 13.04691,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1120,
          "expected_yaw": 31.35,
          "expected_pitch": 0,
          "real_yaw": 13.61373,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1140,
          "expected_yaw": 31.949999999999996,
          "expected_pitch": 0,
          "real_yaw": 14.1906,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1160,
          "expected_yaw": 32.55,
          "expected_pitch": 0,
          "real_yaw": 14.776850000000001,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1180,
          "expected_yaw": 33.150000000000006,
          "expected_pitch": 0,
          "real_yaw": 15.36913,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1200,
          "expected_yaw": 33.75,
          "expected_pitch": 0,
          "real_yaw": 15.965430000000001,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1220,
          "expected_yaw": 34.35,
          "expected_pitch": 0,
          "real_yaw": 16.56374,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1240,
          "expected_yaw": 34.95,
          "expected_pitch": 0,
          "real_yaw": 17.16272,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1260,
          "expected_yaw": 35.550000000000004,
          "expected_pitch": 0,
          "real_yaw": 17.76103,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1280,
          "expected_yaw": 36.150000000000006,
          "expected_pitch": 0,
          "real_yaw": 18.35934,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1300,
          "expected_yaw": 36.75000000000001,
          "expected_pitch": 0,
          "real_yaw": 18.956310000000002,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1320,
          "expected_yaw": 37.35,
          "expected_pitch": 0,
          "real_yaw": 19.55395,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1340,
          "expected_yaw": 37.95,
          "expected_pitch": 0,
          "real_yaw": 20.15092,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1360,
          "expected_yaw": 38.550000000000004,
          "expected_pitch": 0,
          "real_yaw": 20.74923,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1380,
          "expected_yaw": 39.15,
          "expected_pitch": 0,
          "real_yaw": 21.347540000000002,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1400,
          "expected_yaw": 39.75,
          "expected_pitch": 0,
          "real_yaw": 21.94652,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1420,
          "expected_yaw": 40.35,
          "expected_pitch": 0,
          "real_yaw": 22.54684,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1440,
          "expected_yaw": 40.95,
          "expected_pitch": 0,
          "real_yaw": 23.14649,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1460,
          "expected_yaw": 41.550000000000004,
          "expected_pitch": 0,
          "real_yaw": 23.74748,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1480,
          "expected_yaw": 42.150000000000006,
          "expected_pitch": 0,
          "real_yaw": 24.3478,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1500,
          "expected_yaw": 42.75,
          "expected_pitch": 0,
          "real_yaw": 24.94812,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1520,
          "expected_yaw": 43.35,
          "expected_pitch": 0,
          "real_yaw": 25.54777,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1540,
          "expected_yaw": 43.95,
          "expected_pitch": 0,
          "real_yaw": 26.14809,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1560,
          "expected_yaw": 44.550000000000004,
          "expected_pitch": 0,
          "real_yaw": 26.74774,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1580,
          "expected_yaw": 45.150000000000006,
          "expected_pitch": 0,
          "real_yaw": 27.34739,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1600,
          "expected_yaw": 45.75000000000001,
          "expected_pitch": 0,
          "real_yaw": 27.94704,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1620,
          "expected_yaw": 46.35000000000001,
          "expected_pitch": 0,
          "real_yaw": 28.54669,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1640,
          "expected_yaw": 46.95,
          "expected_pitch": 0,
          "real_yaw": 29.14701,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1660,
          "expected_yaw": 47.55,
          "expected_pitch": 0,
          "real_yaw": 29.746660000000002,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1680,
          "expected_yaw": 48.13222222222222,
          "expected_pitch": 0,
          "real_yaw": 30.346980000000002,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1700,
          "expected_yaw": 48.638888888888886,
          "expected_pitch": 0,
          "real_yaw": 30.947300000000002,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1720,
          "expected_yaw": 49.065555555555555,
          "expected_pitch": 0,
          "real_yaw": 31.546950000000002,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1740,
          "expected_yaw": 49.41222222222222,
          "expected_pitch": 0,
          "real_yaw": 32.14727,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1760,
          "expected_yaw": 49.67888888888889,
          "expected_pitch": 0,
          "real_yaw": 32.74692,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1780,
          "expected_yaw": 49.86555555555556,
          "expected_pitch": 0,
          "real_yaw": 33.34724,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1800,
          "expected_yaw": 49.97222222222222,
          "expected_pitch": 0,
          "real_yaw": 33.94689,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1820,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 34.54721,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1840,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 35.146860000000004,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1860,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 35.74718,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1880,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 36.346830000000004,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1900,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 36.94715,
          "real_pitch": 0,
          "cmd_yaw": 30.19557099999996,
          "cmd_pitch": 0
        },
        {
          "t": 1920,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 37.546800000000005,
          "real_pitch": 0,
          "cmd_yaw": 29.595570999999957,
          "cmd_pitch": 0
        },
        {
          "t": 1940,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 38.14712,
          "real_pitch": 0,
          "cmd_yaw": 28.995570999999956,
          "cmd_pitch": 0
        },
        {
          "t": 1960,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 38.74677,
          "real_pitch": 0,
          "cmd_yaw": 28.395570999999954,
          "cmd_pitch": 0
        },
        {
          "t": 1980,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 39.34709,
          "real_pitch": 0,
          "cmd_yaw": 27.795570999999953,
          "cmd_pitch": 0
        },
        {
          "t": 2000,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 39.94674,
          "real_pitch": 0,
          "cmd_yaw": 27.19557099999995,
          "cmd_pitch": 0
        },
        {
          "t": 2020,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 40.54505,
          "real_pitch": 0,
          "cmd_yaw": 26.59557099999995,
          "cmd_pitch": 0
        },
        {
          "t": 2040,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 41.139340000000004,
          "real_pitch": 0,
          "cmd_yaw": 25.99557099999995,
          "cmd_pitch": 0
        },
        {
          "t": 2060,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 41.72894,
          "real_pitch": 0,
          "cmd_yaw": 25.395570999999947,
          "cmd_pitch": 0
        },
        {
          "t": 2080,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 42.30983,
          "real_pitch": 0,
          "cmd_yaw": 24.795570999999946,
          "cmd_pitch": 0
        },
        {
          "t": 2100,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 42.88134,
          "real_pitch": 0,
          "cmd_yaw": 24.195570999999944,
          "cmd_pitch": 0
        },
        {
          "t": 2120,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 43.44079,
          "real_pitch": 0,
          "cmd_yaw": 23.595570999999943,
          "cmd_pitch": 0
        },
        {
          "t": 2140,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 43.98818,
          "real_pitch": 0,
          "cmd_yaw": 22.99557099999994,
          "cmd_pitch": 0
        },
        {
          "t": 2160,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 44.52284,
          "real_pitch": 0,
          "cmd_yaw": 22.39557099999994,
          "cmd_pitch": 0
        },
        {
          "t": 2180,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 45.04477,
          "real_pitch": 0,
          "cmd_yaw": 21.79557099999994,
          "cmd_pitch": 0
        },
        {
          "t": 2200,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 45.55464,
          "real_pitch": 0,
          "cmd_yaw": 21.195570999999937,
          "cmd_pitch": 0
        },
        {
          "t": 2220,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 46.05245,
          "real_pitch": 0,
          "cmd_yaw": 20.595570999999936,
          "cmd_pitch": 0
        },
        {
          "t": 2240,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 46.53954,
          "real_pitch": 0,
          "cmd_yaw": 19.995570999999934,
          "cmd_pitch": 0
        },
        {
          "t": 2260,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 47.01457,
          "real_pitch": 0,
          "cmd_yaw": 19.395570999999933,
          "cmd_pitch": 0
        },
        {
          "t": 2280,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 47.478880000000004,
          "real_pitch": 0,
          "cmd_yaw": 18.79557099999993,
          "cmd_pitch": 0
        },
        {
          "t": 2300,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 47.93113,
          "real_pitch": 0,
          "cmd_yaw": 18.19557099999993,
          "cmd_pitch": 0
        },
        {
          "t": 2320,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 48.371990000000004,
          "real_pitch": 0,
          "cmd_yaw": 17.59557099999993,
          "cmd_pitch": 0
        },
        {
          "t": 2340,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 48.80146,
          "real_pitch": 0,
          "cmd_yaw": 16.995570999999927,
          "cmd_pitch": 0
        },
        {
          "t": 2360,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 49.2182,
          "real_pitch": 0,
          "cmd_yaw": 16.39557099999993,
          "cmd_pitch": 0
        },
        {
          "t": 2380,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 49.62355,
          "real_pitch": 0,
          "cmd_yaw": 15.79557099999993,
          "cmd_pitch": 0
        },
        {
          "t": 2400,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.01617,
          "real_pitch": 0,
          "cmd_yaw": 15.19557099999993,
          "cmd_pitch": 0
        },
        {
          "t": 2420,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.396730000000005,
          "real_pitch": 0,
          "cmd_yaw": 14.59557099999993,
          "cmd_pitch": 0
        },
        {
          "t": 2440,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.76523,
          "real_pitch": 0,
          "cmd_yaw": 13.99557099999993,
          "cmd_pitch": 0
        },
        {
          "t": 2460,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 51.12234,
          "real_pitch": 0,
          "cmd_yaw": 13.395570999999931,
          "cmd_pitch": 0
        },
        {
          "t": 2480,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 51.46672,
          "real_pitch": 0,
          "cmd_yaw": 12.795570999999931,
          "cmd_pitch": 0
        },
        {
          "t": 2500,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 51.799040000000005,
          "real_pitch": 0,
          "cmd_yaw": 12.195570999999932,
          "cmd_pitch": 0
        },
        {
          "t": 2520,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 52.11997,
          "real_pitch": 0,
          "cmd_yaw": 11.595570999999932,
          "cmd_pitch": 0
        },
        {
          "t": 2540,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 52.42884,
          "real_pitch": 0,
          "cmd_yaw": 10.995570999999932,
          "cmd_pitch": 0
        },
        {
          "t": 2560,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 52.72565,
          "real_pitch": 0,
          "cmd_yaw": 10.395570999999933,
          "cmd_pitch": 0
        },
        {
          "t": 2580,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 53.010400000000004,
          "real_pitch": 0,
          "cmd_yaw": 9.795570999999933,
          "cmd_pitch": 0
        },
        {
          "t": 2600,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 53.28309,
          "real_pitch": 0,
          "cmd_yaw": 9.195570999999934,
          "cmd_pitch": 0
        },
        {
          "t": 2620,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 53.54372,
          "real_pitch": 0,
          "cmd_yaw": 8.595570999999934,
          "cmd_pitch": 0
        },
        {
          "t": 2640,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 53.79229,
          "real_pitch": 0,
          "cmd_yaw": 7.995570999999934,
          "cmd_pitch": 0
        },
        {
          "t": 2660,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 54.02947,
          "real_pitch": 0,
          "cmd_yaw": 7.395570999999935,
          "cmd_pitch": 0
        },
        {
          "t": 2680,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 54.25392,
          "real_pitch": 0,
          "cmd_yaw": 6.795570999999935,
          "cmd_pitch": 0
        },
        {
          "t": 2700,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 54.46698,
          "real_pitch": 0,
          "cmd_yaw": 6.195570999999935,
          "cmd_pitch": 0
        },
        {
          "t": 2720,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 54.66731,
          "real_pitch": 0,
          "cmd_yaw": 5.595570999999936,
          "cmd_pitch": 0
        },
        {
          "t": 2740,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 54.85625,
          "real_pitch": 0,
          "cmd_yaw": 4.995570999999936,
          "cmd_pitch": 0
        },
        {
          "t": 2760,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 55.03313,
          "real_pitch": 0,
          "cmd_yaw": 4.3955709999999355,
          "cmd_pitch": 0
        },
        {
          "t": 2780,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 55.19795,
          "real_pitch": 0,
          "cmd_yaw": 3.7955709999999354,
          "cmd_pitch": 0
        },
        {
          "t": 2800,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 55.35071,
          "real_pitch": 0,
          "cmd_yaw": 3.1955709999999353,
          "cmd_pitch": 0
        },
        {
          "t": 2820,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 55.49141,
          "real_pitch": 0,
          "cmd_yaw": 2.5955709999999352,
          "cmd_pitch": 0
        },
        {
          "t": 2840,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 55.62005,
          "real_pitch": 0,
          "cmd_yaw": 1.9955709999999351,
          "cmd_pitch": 0
        },
        {
          "t": 2860,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 55.736630000000005,
          "real_pitch": 0,
          "cmd_yaw": 1.3955709999999353,
          "cmd_pitch": 0
        },
        {
          "t": 2880,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 55.84115,
          "real_pitch": 0,
          "cmd_yaw": 0.7955709999999353,
          "cmd_pitch": 0
        },
        {
          "t": 2900,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 55.93428,
          "real_pitch": 0,
          "cmd_yaw": 0.19557099999993532,
          "cmd_pitch": 0
        },
        {
          "t": 2920,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 56.01468,
          "real_pitch": 0,
          "cmd_yaw": -0.40442900000006465,
          "cmd_pitch": 0
        },
        {
          "t": 2940,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 56.083690000000004,
          "real_pitch": 0,
          "cmd_yaw": -1.0044290000000649,
          "cmd_pitch": 0
        },
        {
          "t": 2960,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 56.140640000000005,
          "real_pitch": 0,
          "cmd_yaw": -1.604429000000065,
          "cmd_pitch": 0
        },
        {
          "t": 2980,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 56.18486,
          "real_pitch": 0,
          "cmd_yaw": -2.204429000000065,
          "cmd_pitch": 0
        },
        {
          "t": 3000,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 56.217690000000005,
          "real_pitch": 0,
          "cmd_yaw": -2.804429000000065,
          "cmd_pitch": 0
        },
        {
          "t": 3020,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 56.23846,
          "real_pitch": 0,
          "cmd_yaw": -3.4044290000000648,
          "cmd_pitch": 0
        },
        {
          "t": 3040,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 56.247170000000004,
          "real_pitch": 0,
          "cmd_yaw": -4.004429000000064,
          "cmd_pitch": 0
        },
        {
          "t": 3060,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 56.24382,
          "real_pitch": 0,
          "cmd_yaw": -4.604429000000064,
          "cmd_pitch": 0
        },
        {
          "t": 3080,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 56.22908,
          "real_pitch": 0,
          "cmd_yaw": -5.204429000000063,
          "cmd_pitch": 0
        },
        {
          "t": 3100,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 56.20161,
          "real_pitch": 0,
          "cmd_yaw": -5.804429000000063,
          "cmd_pitch": 0
        },
        {
          "t": 3120,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 56.16208,
          "real_pitch": 0,
          "cmd_yaw": -6.4044290000000625,
          "cmd_pitch": 0
        },
        {
          "t": 3140,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 56.111160000000005,
          "real_pitch": 0,
          "cmd_yaw": -7.004429000000062,
          "cmd_pitch": 0
        },
        {
          "t": 3160,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 56.04751,
          "real_pitch": 0,
          "cmd_yaw": -7.604429000000062,
          "cmd_pitch": 0
        },
        {
          "t": 3180,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 55.97247,
          "real_pitch": 0,
          "cmd_yaw": -8.204429000000061,
          "cmd_pitch": 0
        },
        {
          "t": 3200,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 55.88537,
          "real_pitch": 0,
          "cmd_yaw": -8.804429000000061,
          "cmd_pitch": 0
        },
        {
          "t": 3220,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 55.786210000000004,
          "real_pitch": 0,
          "cmd_yaw": -9.40442900000006,
          "cmd_pitch": 0
        },
        {
          "t": 3240,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 55.67499,
          "real_pitch": 0,
          "cmd_yaw": -10.00442900000006,
          "cmd_pitch": 0
        },
        {
          "t": 3260,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 55.55171,
          "real_pitch": 0,
          "cmd_yaw": -10.055528999999984,
          "cmd_pitch": 0
        },
        {
          "t": 3280,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 55.41637,
          "real_pitch": 0,
          "cmd_yaw": -9.736608999999993,
          "cmd_pitch": 0
        },
        {
          "t": 3300,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 55.26897,
          "real_pitch": 0,
          "cmd_yaw": -9.393569000000005,
          "cmd_pitch": 0
        },
        {
          "t": 3320,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 55.10951,
          "real_pitch": 0,
          "cmd_yaw": -9.02640900000002,
          "cmd_pitch": 0
        },
        {
          "t": 3340,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 54.93866,
          "real_pitch": 0,
          "cmd_yaw": -8.635128999999983,
          "cmd_pitch": 0
        },
        {
          "t": 3360,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 54.75575,
          "real_pitch": 0,
          "cmd_yaw": -8.225088999999988,
          "cmd_pitch": 0
        },
        {
          "t": 3380,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 54.56279,
          "real_pitch": 0,
          "cmd_yaw": -7.786909,
          "cmd_pitch": 0
        },
        {
          "t": 3400,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 54.363130000000005,
          "real_pitch": 0,
          "cmd_yaw": -7.340689000000003,
          "cmd_pitch": 0
        },
        {
          "t": 3420,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 54.15945,
          "real_pitch": 0,
          "cmd_yaw": -6.901169000000044,
          "cmd_pitch": 0
        },
        {
          "t": 3440,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 53.95577,
          "real_pitch": 0,
          "cmd_yaw": -6.469688999999965,
          "cmd_pitch": 0
        },
        {
          "t": 3460,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 53.75544,
          "real_pitch": 0,
          "cmd_yaw": -6.062329000000011,
          "cmd_pitch": 0
        },
        {
          "t": 3480,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 53.56181,
          "real_pitch": 0,
          "cmd_yaw": -5.681768999999994,
          "cmd_pitch": 0
        },
        {
          "t": 3500,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 53.375550000000004,
          "real_pitch": 0,
          "cmd_yaw": -5.334709000000009,
          "cmd_pitch": 0
        },
        {
          "t": 3520,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 53.19867,
          "real_pitch": 0,
          "cmd_yaw": -5.0064090000000245,
          "cmd_pitch": 0
        },
        {
          "t": 3540,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 53.03117,
          "real_pitch": 0,
          "cmd_yaw": -4.708928999999975,
          "cmd_pitch": 0
        },
        {
          "t": 3560,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 52.87238,
          "real_pitch": 0,
          "cmd_yaw": -4.4302090000000245,
          "cmd_pitch": 0
        },
        {
          "t": 3580,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 52.722300000000004,
          "real_pitch": 0,
          "cmd_yaw": -4.164888999999979,
          "cmd_pitch": 0
        },
        {
          "t": 3600,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 52.57959,
          "real_pitch": 0,
          "cmd_yaw": -3.916989000000035,
          "cmd_pitch": 0
        },
        {
          "t": 3620,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 52.444250000000004,
          "real_pitch": 0,
          "cmd_yaw": -3.6757890000000004,
          "cmd_pitch": 0
        },
        {
          "t": 3640,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 52.31561,
          "real_pitch": 0,
          "cmd_yaw": -3.4493290000000116,
          "cmd_pitch": 0
        },
        {
          "t": 3660,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 52.193000000000005,
          "real_pitch": 0,
          "cmd_yaw": -3.2322489999999733,
          "cmd_pitch": 0
        },
        {
          "t": 3680,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 52.07709,
          "real_pitch": 0,
          "cmd_yaw": -3.0232090000000427,
          "cmd_pitch": 0
        },
        {
          "t": 3700,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 51.96654,
          "real_pitch": 0,
          "cmd_yaw": -2.831588999999957,
          "cmd_pitch": 0
        },
        {
          "t": 3720,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 51.86135,
          "real_pitch": 0,
          "cmd_yaw": -2.642649000000026,
          "cmd_pitch": 0
        },
        {
          "t": 3740,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 51.761520000000004,
          "real_pitch": 0,
          "cmd_yaw": -2.4644290000000013,
          "cmd_pitch": 0
        },
        {
          "t": 3760,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 51.66772,
          "real_pitch": 0,
          "cmd_yaw": -2.2969290000000258,
          "cmd_pitch": 0
        },
        {
          "t": 3780,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 51.578610000000005,
          "real_pitch": 0,
          "cmd_yaw": -2.1455089999999957,
          "cmd_pitch": 0
        },
        {
          "t": 3800,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 51.49419,
          "real_pitch": 0,
          "cmd_yaw": -1.9954290000000214,
          "cmd_pitch": 0
        },
        {
          "t": 3820,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 51.41446,
          "real_pitch": 0,
          "cmd_yaw": -1.8547289999999976,
          "cmd_pitch": 0
        },
        {
          "t": 3840,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 51.338750000000005,
          "real_pitch": 0,
          "cmd_yaw": -1.7234089999999669,
          "cmd_pitch": 0
        },
        {
          "t": 3860,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 51.26706,
          "real_pitch": 0,
          "cmd_yaw": -1.5961090000000469,
          "cmd_pitch": 0
        },
        {
          "t": 3880,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 51.19939,
          "real_pitch": 0,
          "cmd_yaw": -1.4768489999999788,
          "cmd_pitch": 0
        },
        {
          "t": 3900,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 51.13574,
          "real_pitch": 0,
          "cmd_yaw": -1.3656290000000042,
          "cmd_pitch": 0
        },
        {
          "t": 3920,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 51.07477,
          "real_pitch": 0,
          "cmd_yaw": -1.262448999999981,
          "cmd_pitch": 0
        },
        {
          "t": 3940,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 51.01782,
          "real_pitch": 0,
          "cmd_yaw": -1.1565890000000167,
          "cmd_pitch": 0
        },
        {
          "t": 3960,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.96288,
          "real_pitch": 0,
          "cmd_yaw": -1.066808999999998,
          "cmd_pitch": 0
        },
        {
          "t": 3980,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.91196,
          "real_pitch": 0,
          "cmd_yaw": -0.9689889999999849,
          "cmd_pitch": 0
        },
        {
          "t": 4000,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.86305,
          "real_pitch": 0,
          "cmd_yaw": -0.891269000000014,
          "cmd_pitch": 0
        },
        {
          "t": 4020,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.81682,
          "real_pitch": 0,
          "cmd_yaw": -0.8055090000000064,
          "cmd_pitch": 0
        },
        {
          "t": 4040,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.773270000000004,
          "real_pitch": 0,
          "cmd_yaw": -0.7291289999999918,
          "cmd_pitch": 0
        },
        {
          "t": 4060,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.73173,
          "real_pitch": 0,
          "cmd_yaw": -0.6581090000000301,
          "cmd_pitch": 0
        },
        {
          "t": 4080,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.69287,
          "real_pitch": 0,
          "cmd_yaw": -0.587088999999969,
          "cmd_pitch": 0
        },
        {
          "t": 4100,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.656020000000005,
          "real_pitch": 0,
          "cmd_yaw": -0.5254490000000004,
          "cmd_pitch": 0
        },
        {
          "t": 4120,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.62051,
          "real_pitch": 0,
          "cmd_yaw": -0.463809000000046,
          "cmd_pitch": 0
        },
        {
          "t": 4140,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.58768,
          "real_pitch": 0,
          "cmd_yaw": -0.4008289999999931,
          "cmd_pitch": 0
        },
        {
          "t": 4160,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.55619,
          "real_pitch": 0,
          "cmd_yaw": -0.35124899999997294,
          "cmd_pitch": 0
        },
        {
          "t": 4180,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.52671,
          "real_pitch": 0,
          "cmd_yaw": -0.2963090000000136,
          "cmd_pitch": 0
        },
        {
          "t": 4200,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.49857,
          "real_pitch": 0,
          "cmd_yaw": -0.24940900000000565,
          "cmd_pitch": 0
        },
        {
          "t": 4220,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.47177,
          "real_pitch": 0,
          "cmd_yaw": -0.2011689999999987,
          "cmd_pitch": 0
        },
        {
          "t": 4240,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.446310000000004,
          "real_pitch": 0,
          "cmd_yaw": -0.15560899999998978,
          "cmd_pitch": 0
        },
        {
          "t": 4260,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.42286,
          "real_pitch": 0,
          "cmd_yaw": -0.11272900000003572,
          "cmd_pitch": 0
        },
        {
          "t": 4280,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.40008,
          "real_pitch": 0,
          "cmd_yaw": -0.07788899999997623,
          "cmd_pitch": 0
        },
        {
          "t": 4300,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.378640000000004,
          "real_pitch": 0,
          "cmd_yaw": -0.03634900000002117,
          "cmd_pitch": 0
        },
        {
          "t": 4320,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.358540000000005,
          "real_pitch": 0,
          "cmd_yaw": -0.0015090000000185233,
          "cmd_pitch": 0
        },
        {
          "t": 4340,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.339110000000005,
          "real_pitch": 0,
          "cmd_yaw": 0.030650999999986106,
          "cmd_pitch": 0
        },
        {
          "t": 4360,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.321020000000004,
          "real_pitch": 0,
          "cmd_yaw": 0.06549099999998875,
          "cmd_pitch": 0
        },
        {
          "t": 4380,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.3036,
          "real_pitch": 0,
          "cmd_yaw": 0.09363099999999636,
          "cmd_pitch": 0
        },
        {
          "t": 4400,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.28752,
          "real_pitch": 0,
          "cmd_yaw": 0.12445100000000198,
          "cmd_pitch": 0
        },
        {
          "t": 4420,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.272110000000005,
          "real_pitch": 0,
          "cmd_yaw": 0.14857100000001255,
          "cmd_pitch": 0
        },
        {
          "t": 4440,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.25737,
          "real_pitch": 0,
          "cmd_yaw": 0.1753709999999643,
          "cmd_pitch": 0
        },
        {
          "t": 4460,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.243970000000004,
          "real_pitch": 0,
          "cmd_yaw": 0.20083100000001652,
          "cmd_pitch": 0
        },
        {
          "t": 4480,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.23057,
          "real_pitch": 0,
          "cmd_yaw": 0.21959099999997422,
          "cmd_pitch": 0
        },
        {
          "t": 4500,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.21851,
          "real_pitch": 0,
          "cmd_yaw": 0.24639100000002545,
          "cmd_pitch": 0
        },
        {
          "t": 4520,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.20712,
          "real_pitch": 0,
          "cmd_yaw": 0.26247099999998513,
          "cmd_pitch": 0
        },
        {
          "t": 4540,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.195730000000005,
          "real_pitch": 0,
          "cmd_yaw": 0.28123099999998546,
          "cmd_pitch": 0
        },
        {
          "t": 4560,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.18501,
          "real_pitch": 0,
          "cmd_yaw": 0.3040109999999828,
          "cmd_pitch": 0
        },
        {
          "t": 4580,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.17563,
          "real_pitch": 0,
          "cmd_yaw": 0.321431000000041,
          "cmd_pitch": 0
        },
        {
          "t": 4600,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.166250000000005,
          "real_pitch": 0,
          "cmd_yaw": 0.33215100000000464,
          "cmd_pitch": 0
        },
        {
          "t": 4620,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.156870000000005,
          "real_pitch": 0,
          "cmd_yaw": 0.3509109999999481,
          "cmd_pitch": 0
        },
        {
          "t": 4640,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.148830000000004,
          "real_pitch": 0,
          "cmd_yaw": 0.3696709999999911,
          "cmd_pitch": 0
        },
        {
          "t": 4660,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.14079,
          "real_pitch": 0,
          "cmd_yaw": 0.37771099999999935,
          "cmd_pitch": 0
        },
        {
          "t": 4680,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.13342,
          "real_pitch": 0,
          "cmd_yaw": 0.39379100000000167,
          "cmd_pitch": 0
        },
        {
          "t": 4700,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.12605,
          "real_pitch": 0,
          "cmd_yaw": 0.40451100000000795,
          "cmd_pitch": 0
        },
        {
          "t": 4720,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.119350000000004,
          "real_pitch": 0,
          "cmd_yaw": 0.41925100000001125,
          "cmd_pitch": 0
        },
        {
          "t": 4740,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.11332,
          "real_pitch": 0,
          "cmd_yaw": 0.4286309999999617,
          "cmd_pitch": 0
        },
        {
          "t": 4760,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.10729,
          "real_pitch": 0,
          "cmd_yaw": 0.4366710000000126,
          "cmd_pitch": 0
        },
        {
          "t": 4780,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.10126,
          "real_pitch": 0,
          "cmd_yaw": 0.44873100000001787,
          "cmd_pitch": 0
        },
        {
          "t": 4800,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.0959,
          "real_pitch": 0,
          "cmd_yaw": 0.4607909999999663,
          "cmd_pitch": 0
        },
        {
          "t": 4820,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.090540000000004,
          "real_pitch": 0,
          "cmd_yaw": 0.4674910000000182,
          "cmd_pitch": 0
        },
        {
          "t": 4840,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.08585,
          "real_pitch": 0,
          "cmd_yaw": 0.47821099999996763,
          "cmd_pitch": 0
        },
        {
          "t": 4860,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.081160000000004,
          "real_pitch": 0,
          "cmd_yaw": 0.4835710000000205,
          "cmd_pitch": 0
        },
        {
          "t": 4880,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.07714,
          "real_pitch": 0,
          "cmd_yaw": 0.49295099999997094,
          "cmd_pitch": 0
        },
        {
          "t": 4900,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.07312,
          "real_pitch": 0,
          "cmd_yaw": 0.4969710000000248,
          "cmd_pitch": 0
        },
        {
          "t": 4920,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.0691,
          "real_pitch": 0,
          "cmd_yaw": 0.5050109999999762,
          "cmd_pitch": 0
        },
        {
          "t": 4940,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.06508,
          "real_pitch": 0,
          "cmd_yaw": 0.5130510000000271,
          "cmd_pitch": 0
        },
        {
          "t": 4960,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.061730000000004,
          "real_pitch": 0,
          "cmd_yaw": 0.5210909999999785,
          "cmd_pitch": 0
        },
        {
          "t": 4980,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.05838,
          "real_pitch": 0,
          "cmd_yaw": 0.5237709999999766,
          "cmd_pitch": 0
        },
        {
          "t": 5000,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.05503,
          "real_pitch": 0,
          "cmd_yaw": 0.5304710000000284,
          "cmd_pitch": 0
        },
        {
          "t": 5020,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.052350000000004,
          "real_pitch": 0,
          "cmd_yaw": 0.5371709999999809,
          "cmd_pitch": 0
        },
        {
          "t": 5040,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.04967,
          "real_pitch": 0,
          "cmd_yaw": 0.5385109999999799,
          "cmd_pitch": 0
        },
        {
          "t": 5060,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.04699,
          "real_pitch": 0,
          "cmd_yaw": 0.5438710000000327,
          "cmd_pitch": 0
        },
        {
          "t": 5080,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.04431,
          "real_pitch": 0,
          "cmd_yaw": 0.5492309999999861,
          "cmd_pitch": 0
        },
        {
          "t": 5100,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.042300000000004,
          "real_pitch": 0,
          "cmd_yaw": 0.5545909999999822,
          "cmd_pitch": 0
        },
        {
          "t": 5120,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.03962,
          "real_pitch": 0,
          "cmd_yaw": 0.5545909999999822,
          "cmd_pitch": 0
        },
        {
          "t": 5140,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.03761,
          "real_pitch": 0,
          "cmd_yaw": 0.5639710000000321,
          "cmd_pitch": 0
        },
        {
          "t": 5160,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.0356,
          "real_pitch": 0,
          "cmd_yaw": 0.5639709999999895,
          "cmd_pitch": 0
        },
        {
          "t": 5180,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.033590000000004,
          "real_pitch": 0,
          "cmd_yaw": 0.5679909999999865,
          "cmd_pitch": 0
        },
        {
          "t": 5200,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.032250000000005,
          "real_pitch": 0,
          "cmd_yaw": 0.5720109999999835,
          "cmd_pitch": 0
        },
        {
          "t": 5220,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.03024,
          "real_pitch": 0,
          "cmd_yaw": 0.5706709999999845,
          "cmd_pitch": 0
        },
        {
          "t": 5240,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.0289,
          "real_pitch": 0,
          "cmd_yaw": 0.5787110000000354,
          "cmd_pitch": 0
        },
        {
          "t": 5260,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.02689,
          "real_pitch": 0,
          "cmd_yaw": 0.5773709999999938,
          "cmd_pitch": 0
        },
        {
          "t": 5280,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.02555,
          "real_pitch": 0,
          "cmd_yaw": 0.5854109999999878,
          "cmd_pitch": 0
        },
        {
          "t": 5300,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.024210000000004,
          "real_pitch": 0,
          "cmd_yaw": 0.5840709999999888,
          "cmd_pitch": 0
        },
        {
          "t": 5320,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.022870000000005,
          "real_pitch": 0,
          "cmd_yaw": 0.5867509999999868,
          "cmd_pitch": 0
        },
        {
          "t": 5340,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.02153,
          "real_pitch": 0,
          "cmd_yaw": 0.5894309999999848,
          "cmd_pitch": 0
        },
        {
          "t": 5360,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.02086,
          "real_pitch": 0,
          "cmd_yaw": 0.5921110000000397,
          "cmd_pitch": 0
        },
        {
          "t": 5380,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.01952,
          "real_pitch": 0,
          "cmd_yaw": 0.589430999999999,
          "cmd_pitch": 0
        },
        {
          "t": 5400,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.01818,
          "real_pitch": 0,
          "cmd_yaw": 0.5961309999999941,
          "cmd_pitch": 0
        },
        {
          "t": 5420,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.01751,
          "real_pitch": 0,
          "cmd_yaw": 0.5988109999999921,
          "cmd_pitch": 0
        },
        {
          "t": 5440,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.01684,
          "real_pitch": 0,
          "cmd_yaw": 0.5961309999999941,
          "cmd_pitch": 0
        },
        {
          "t": 5460,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.0155,
          "real_pitch": 0,
          "cmd_yaw": 0.5974709999999931,
          "cmd_pitch": 0
        },
        {
          "t": 5480,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.01483,
          "real_pitch": 0,
          "cmd_yaw": 0.6041709999999881,
          "cmd_pitch": 0
        },
        {
          "t": 5500,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.014160000000004,
          "real_pitch": 0,
          "cmd_yaw": 0.6014909999999901,
          "cmd_pitch": 0
        },
        {
          "t": 5520,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.013490000000004,
          "real_pitch": 0,
          "cmd_yaw": 0.6028309999999891,
          "cmd_pitch": 0
        },
        {
          "t": 5540,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.012820000000005,
          "real_pitch": 0,
          "cmd_yaw": 0.6041709999999881,
          "cmd_pitch": 0
        },
        {
          "t": 5560,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.01215,
          "real_pitch": 0,
          "cmd_yaw": 0.6055109999999871,
          "cmd_pitch": 0
        },
        {
          "t": 5580,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.01148,
          "real_pitch": 0,
          "cmd_yaw": 0.606851000000043,
          "cmd_pitch": 0
        },
        {
          "t": 5600,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.01081,
          "real_pitch": 0,
          "cmd_yaw": 0.6081909999999994,
          "cmd_pitch": 0
        },
        {
          "t": 5620,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.01014,
          "real_pitch": 0,
          "cmd_yaw": 0.6095309999999984,
          "cmd_pitch": 0
        },
        {
          "t": 5640,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.00947,
          "real_pitch": 0,
          "cmd_yaw": 0.6108709999999974,
          "cmd_pitch": 0
        },
        {
          "t": 5660,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.0088,
          "real_pitch": 0,
          "cmd_yaw": 0.6122109999999964,
          "cmd_pitch": 0
        },
        {
          "t": 5680,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.0088,
          "real_pitch": 0,
          "cmd_yaw": 0.6135509999999954,
          "cmd_pitch": 0
        },
        {
          "t": 5700,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.00813,
          "real_pitch": 0,
          "cmd_yaw": 0.6095309999999984,
          "cmd_pitch": 0
        },
        {
          "t": 5720,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.00746,
          "real_pitch": 0,
          "cmd_yaw": 0.6148909999999944,
          "cmd_pitch": 0
        },
        {
          "t": 5740,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.00746,
          "real_pitch": 0,
          "cmd_yaw": 0.6162309999999934,
          "cmd_pitch": 0
        },
        {
          "t": 5760,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.00679,
          "real_pitch": 0,
          "cmd_yaw": 0.6122109999999964,
          "cmd_pitch": 0
        },
        {
          "t": 5780,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.00679,
          "real_pitch": 0,
          "cmd_yaw": 0.6175709999999924,
          "cmd_pitch": 0
        },
        {
          "t": 5800,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.00612,
          "real_pitch": 0,
          "cmd_yaw": 0.6135509999999954,
          "cmd_pitch": 0
        },
        {
          "t": 5820,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.00612,
          "real_pitch": 0,
          "cmd_yaw": 0.6189109999999914,
          "cmd_pitch": 0
        },
        {
          "t": 5840,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.00545,
          "real_pitch": 0,
          "cmd_yaw": 0.6148909999999944,
          "cmd_pitch": 0
        },
        {
          "t": 5860,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.00545,
          "real_pitch": 0,
          "cmd_yaw": 0.6202509999999904,
          "cmd_pitch": 0
        },
        {
          "t": 5880,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.004780000000004,
          "real_pitch": 0,
          "cmd_yaw": 0.6162309999999934,
          "cmd_pitch": 0
        },
        {
          "t": 5900,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.004780000000004,
          "real_pitch": 0,
          "cmd_yaw": 0.6215909999999895,
          "cmd_pitch": 0
        },
        {
          "t": 5920,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.004110000000004,
          "real_pitch": 0,
          "cmd_yaw": 0.6175709999999924,
          "cmd_pitch": 0
        },
        {
          "t": 5940,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.004110000000004,
          "real_pitch": 0,
          "cmd_yaw": 0.6229309999999885,
          "cmd_pitch": 0
        },
        {
          "t": 5960,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.004110000000004,
          "real_pitch": 0,
          "cmd_yaw": 0.6189109999999914,
          "cmd_pitch": 0
        },
        {
          "t": 5980,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.003440000000005,
          "real_pitch": 0,
          "cmd_yaw": 0.6189109999999914,
          "cmd_pitch": 0
        },
        {
          "t": 6000,
          "expected_yaw": 50,
          "expected_pitch": 0,
          "real_yaw": 50.003440000000005,
          "real_pitch": 0,
          "cmd_yaw": 0.6242709999999875,
          "cmd_pitch": 0
        }
      ]
    },
    {
      "id": "d80_axis_current",
      "name": "80° одна ось Z · текущий ff",
      "cfg": {
        "stepDeg": 80,
        "diagonal": false,
        "controlLaw": "ff",
        "durationMs": 6000
      },
      "notes": "Текущий закон (production-совместимый ff), калиброванные константы.",
      "metrics": {
        "overshootX": 0,
        "overshootZ": 6.24776,
        "finalErrX": 0,
        "finalErrZ": -0.05562,
        "cmdFlip": 0,
        "TV": 0,
        "maxDeviationFromLine": 0,
        "deviationAtMs": 0,
        "numberOfZSignChanges": 2,
        "settleMs": 5500,
        "T_phys": 2997.666667
      },
      "theory": {
        "T_min": 2997.666667,
        "T_move": 2816.666667,
        "deadTimeMs": 181,
        "regime": "trapezoid",
        "a_eff": 200,
        "platform": "rk3588_mali"
      },
      "samples": [
        {
          "t": 0,
          "expected_yaw": 0,
          "expected_pitch": 0,
          "real_yaw": -0.01273,
          "real_pitch": 0,
          "cmd_yaw": 0.627131,
          "cmd_pitch": 0
        },
        {
          "t": 20,
          "expected_yaw": 0.04,
          "expected_pitch": 0,
          "real_yaw": -0.02479,
          "real_pitch": 0,
          "cmd_yaw": 1.0489709999999999,
          "cmd_pitch": 0
        },
        {
          "t": 40,
          "expected_yaw": 0.16,
          "expected_pitch": 0,
          "real_yaw": -0.03752,
          "real_pitch": 0,
          "cmd_yaw": 1.648971,
          "cmd_pitch": 0
        },
        {
          "t": 60,
          "expected_yaw": 0.36,
          "expected_pitch": 0,
          "real_yaw": -0.05025,
          "real_pitch": 0,
          "cmd_yaw": 2.248971,
          "cmd_pitch": 0
        },
        {
          "t": 80,
          "expected_yaw": 0.64,
          "expected_pitch": 0,
          "real_yaw": -0.06298000000000001,
          "real_pitch": 0,
          "cmd_yaw": 2.848971,
          "cmd_pitch": 0
        },
        {
          "t": 100,
          "expected_yaw": 1,
          "expected_pitch": 0,
          "real_yaw": -0.07437,
          "real_pitch": 0,
          "cmd_yaw": 3.4489710000000002,
          "cmd_pitch": 0
        },
        {
          "t": 120,
          "expected_yaw": 1.44,
          "expected_pitch": 0,
          "real_yaw": -0.08509,
          "real_pitch": 0,
          "cmd_yaw": 4.048971000000001,
          "cmd_pitch": 0
        },
        {
          "t": 140,
          "expected_yaw": 1.9600000000000004,
          "expected_pitch": 0,
          "real_yaw": -0.09179,
          "real_pitch": 0,
          "cmd_yaw": 4.648971,
          "cmd_pitch": 0
        },
        {
          "t": 160,
          "expected_yaw": 2.5500000000000003,
          "expected_pitch": 0,
          "real_yaw": -0.09246,
          "real_pitch": 0,
          "cmd_yaw": 5.248971,
          "cmd_pitch": 0
        },
        {
          "t": 180,
          "expected_yaw": 3.15,
          "expected_pitch": 0,
          "real_yaw": -0.08509,
          "real_pitch": 0,
          "cmd_yaw": 5.848971,
          "cmd_pitch": 0
        },
        {
          "t": 200,
          "expected_yaw": 3.7500000000000004,
          "expected_pitch": 0,
          "real_yaw": -0.06767000000000001,
          "real_pitch": 0,
          "cmd_yaw": 6.448970999999999,
          "cmd_pitch": 0
        },
        {
          "t": 220,
          "expected_yaw": 4.35,
          "expected_pitch": 0,
          "real_yaw": -0.03953,
          "real_pitch": 0,
          "cmd_yaw": 7.048970999999999,
          "cmd_pitch": 0
        },
        {
          "t": 240,
          "expected_yaw": 4.949999999999999,
          "expected_pitch": 0,
          "real_yaw": 0.00134,
          "real_pitch": 0,
          "cmd_yaw": 7.648970999999999,
          "cmd_pitch": 0
        },
        {
          "t": 260,
          "expected_yaw": 5.550000000000001,
          "expected_pitch": 0,
          "real_yaw": 0.05427,
          "real_pitch": 0,
          "cmd_yaw": 8.248970999999997,
          "cmd_pitch": 0
        },
        {
          "t": 280,
          "expected_yaw": 6.15,
          "expected_pitch": 0,
          "real_yaw": 0.11993000000000001,
          "real_pitch": 0,
          "cmd_yaw": 8.848970999999999,
          "cmd_pitch": 0
        },
        {
          "t": 300,
          "expected_yaw": 6.75,
          "expected_pitch": 0,
          "real_yaw": 0.19832,
          "real_pitch": 0,
          "cmd_yaw": 9.448970999999998,
          "cmd_pitch": 0
        },
        {
          "t": 320,
          "expected_yaw": 7.3500000000000005,
          "expected_pitch": 0,
          "real_yaw": 0.28743,
          "real_pitch": 0,
          "cmd_yaw": 10.048970999999998,
          "cmd_pitch": 0
        },
        {
          "t": 340,
          "expected_yaw": 7.950000000000001,
          "expected_pitch": 0,
          "real_yaw": 0.3886,
          "real_pitch": 0,
          "cmd_yaw": 10.648970999999998,
          "cmd_pitch": 0
        },
        {
          "t": 360,
          "expected_yaw": 8.55,
          "expected_pitch": 0,
          "real_yaw": 0.50116,
          "real_pitch": 0,
          "cmd_yaw": 11.248970999999997,
          "cmd_pitch": 0
        },
        {
          "t": 380,
          "expected_yaw": 9.15,
          "expected_pitch": 0,
          "real_yaw": 0.62511,
          "real_pitch": 0,
          "cmd_yaw": 11.848970999999997,
          "cmd_pitch": 0
        },
        {
          "t": 400,
          "expected_yaw": 9.75,
          "expected_pitch": 0,
          "real_yaw": 0.7604500000000001,
          "real_pitch": 0,
          "cmd_yaw": 12.448970999999997,
          "cmd_pitch": 0
        },
        {
          "t": 420,
          "expected_yaw": 10.350000000000001,
          "expected_pitch": 0,
          "real_yaw": 0.90718,
          "real_pitch": 0,
          "cmd_yaw": 13.048970999999996,
          "cmd_pitch": 0
        },
        {
          "t": 440,
          "expected_yaw": 10.950000000000001,
          "expected_pitch": 0,
          "real_yaw": 1.06597,
          "real_pitch": 0,
          "cmd_yaw": 13.648970999999996,
          "cmd_pitch": 0
        },
        {
          "t": 460,
          "expected_yaw": 11.55,
          "expected_pitch": 0,
          "real_yaw": 1.23682,
          "real_pitch": 0,
          "cmd_yaw": 14.248970999999996,
          "cmd_pitch": 0
        },
        {
          "t": 480,
          "expected_yaw": 12.149999999999999,
          "expected_pitch": 0,
          "real_yaw": 1.41906,
          "real_pitch": 0,
          "cmd_yaw": 14.848970999999995,
          "cmd_pitch": 0
        },
        {
          "t": 500,
          "expected_yaw": 12.75,
          "expected_pitch": 0,
          "real_yaw": 1.6147,
          "real_pitch": 0,
          "cmd_yaw": 15.448970999999995,
          "cmd_pitch": 0
        },
        {
          "t": 520,
          "expected_yaw": 13.35,
          "expected_pitch": 0,
          "real_yaw": 1.82173,
          "real_pitch": 0,
          "cmd_yaw": 16.048970999999995,
          "cmd_pitch": 0
        },
        {
          "t": 540,
          "expected_yaw": 13.950000000000001,
          "expected_pitch": 0,
          "real_yaw": 2.04082,
          "real_pitch": 0,
          "cmd_yaw": 16.648970999999992,
          "cmd_pitch": 0
        },
        {
          "t": 560,
          "expected_yaw": 14.55,
          "expected_pitch": 0,
          "real_yaw": 2.27197,
          "real_pitch": 0,
          "cmd_yaw": 17.248970999999994,
          "cmd_pitch": 0
        },
        {
          "t": 580,
          "expected_yaw": 15.149999999999999,
          "expected_pitch": 0,
          "real_yaw": 2.51518,
          "real_pitch": 0,
          "cmd_yaw": 17.848970999999995,
          "cmd_pitch": 0
        },
        {
          "t": 600,
          "expected_yaw": 15.749999999999998,
          "expected_pitch": 0,
          "real_yaw": 2.7704500000000003,
          "real_pitch": 0,
          "cmd_yaw": 18.448970999999997,
          "cmd_pitch": 0
        },
        {
          "t": 620,
          "expected_yaw": 16.35,
          "expected_pitch": 0,
          "real_yaw": 3.03778,
          "real_pitch": 0,
          "cmd_yaw": 19.048970999999998,
          "cmd_pitch": 0
        },
        {
          "t": 640,
          "expected_yaw": 16.95,
          "expected_pitch": 0,
          "real_yaw": 3.3165,
          "real_pitch": 0,
          "cmd_yaw": 19.648971,
          "cmd_pitch": 0
        },
        {
          "t": 660,
          "expected_yaw": 17.55,
          "expected_pitch": 0,
          "real_yaw": 3.60795,
          "real_pitch": 0,
          "cmd_yaw": 20.248971,
          "cmd_pitch": 0
        },
        {
          "t": 680,
          "expected_yaw": 18.15,
          "expected_pitch": 0,
          "real_yaw": 3.91079,
          "real_pitch": 0,
          "cmd_yaw": 20.848971000000002,
          "cmd_pitch": 0
        },
        {
          "t": 700,
          "expected_yaw": 18.749999999999996,
          "expected_pitch": 0,
          "real_yaw": 4.22569,
          "real_pitch": 0,
          "cmd_yaw": 21.448971000000004,
          "cmd_pitch": 0
        },
        {
          "t": 720,
          "expected_yaw": 19.349999999999998,
          "expected_pitch": 0,
          "real_yaw": 4.55265,
          "real_pitch": 0,
          "cmd_yaw": 22.048971000000005,
          "cmd_pitch": 0
        },
        {
          "t": 740,
          "expected_yaw": 19.95,
          "expected_pitch": 0,
          "real_yaw": 4.89167,
          "real_pitch": 0,
          "cmd_yaw": 22.648971000000007,
          "cmd_pitch": 0
        },
        {
          "t": 760,
          "expected_yaw": 20.55,
          "expected_pitch": 0,
          "real_yaw": 5.24275,
          "real_pitch": 0,
          "cmd_yaw": 23.248971000000008,
          "cmd_pitch": 0
        },
        {
          "t": 780,
          "expected_yaw": 21.15,
          "expected_pitch": 0,
          "real_yaw": 5.6058900000000005,
          "real_pitch": 0,
          "cmd_yaw": 23.84897100000001,
          "cmd_pitch": 0
        },
        {
          "t": 800,
          "expected_yaw": 21.75,
          "expected_pitch": 0,
          "real_yaw": 5.98109,
          "real_pitch": 0,
          "cmd_yaw": 24.44897100000001,
          "cmd_pitch": 0
        },
        {
          "t": 820,
          "expected_yaw": 22.349999999999998,
          "expected_pitch": 0,
          "real_yaw": 6.36835,
          "real_pitch": 0,
          "cmd_yaw": 25.048971000000012,
          "cmd_pitch": 0
        },
        {
          "t": 840,
          "expected_yaw": 22.95,
          "expected_pitch": 0,
          "real_yaw": 6.767,
          "real_pitch": 0,
          "cmd_yaw": 25.648971000000014,
          "cmd_pitch": 0
        },
        {
          "t": 860,
          "expected_yaw": 23.549999999999997,
          "expected_pitch": 0,
          "real_yaw": 7.178380000000001,
          "real_pitch": 0,
          "cmd_yaw": 26.248971000000015,
          "cmd_pitch": 0
        },
        {
          "t": 880,
          "expected_yaw": 24.15,
          "expected_pitch": 0,
          "real_yaw": 7.6011500000000005,
          "real_pitch": 0,
          "cmd_yaw": 26.848971000000017,
          "cmd_pitch": 0
        },
        {
          "t": 900,
          "expected_yaw": 24.75,
          "expected_pitch": 0,
          "real_yaw": 8.03665,
          "real_pitch": 0,
          "cmd_yaw": 27.448971000000018,
          "cmd_pitch": 0
        },
        {
          "t": 920,
          "expected_yaw": 25.35,
          "expected_pitch": 0,
          "real_yaw": 8.48354,
          "real_pitch": 0,
          "cmd_yaw": 28.04897100000002,
          "cmd_pitch": 0
        },
        {
          "t": 940,
          "expected_yaw": 25.95,
          "expected_pitch": 0,
          "real_yaw": 8.942490000000001,
          "real_pitch": 0,
          "cmd_yaw": 28.64897100000002,
          "cmd_pitch": 0
        },
        {
          "t": 960,
          "expected_yaw": 26.549999999999997,
          "expected_pitch": 0,
          "real_yaw": 9.4135,
          "real_pitch": 0,
          "cmd_yaw": 29.248971000000022,
          "cmd_pitch": 0
        },
        {
          "t": 980,
          "expected_yaw": 27.15,
          "expected_pitch": 0,
          "real_yaw": 9.89657,
          "real_pitch": 0,
          "cmd_yaw": 29.848971000000024,
          "cmd_pitch": 0
        },
        {
          "t": 1000,
          "expected_yaw": 27.75,
          "expected_pitch": 0,
          "real_yaw": 10.3917,
          "real_pitch": 0,
          "cmd_yaw": 30.448971000000025,
          "cmd_pitch": 0
        },
        {
          "t": 1020,
          "expected_yaw": 28.35,
          "expected_pitch": 0,
          "real_yaw": 10.89889,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1040,
          "expected_yaw": 28.95,
          "expected_pitch": 0,
          "real_yaw": 11.41747,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1060,
          "expected_yaw": 29.55,
          "expected_pitch": 0,
          "real_yaw": 11.948780000000001,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1080,
          "expected_yaw": 30.150000000000002,
          "expected_pitch": 0,
          "real_yaw": 12.49215,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1100,
          "expected_yaw": 30.750000000000004,
          "expected_pitch": 0,
          "real_yaw": 13.04691,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1120,
          "expected_yaw": 31.35,
          "expected_pitch": 0,
          "real_yaw": 13.61373,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1140,
          "expected_yaw": 31.949999999999996,
          "expected_pitch": 0,
          "real_yaw": 14.1906,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1160,
          "expected_yaw": 32.55,
          "expected_pitch": 0,
          "real_yaw": 14.776850000000001,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1180,
          "expected_yaw": 33.150000000000006,
          "expected_pitch": 0,
          "real_yaw": 15.36913,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1200,
          "expected_yaw": 33.75,
          "expected_pitch": 0,
          "real_yaw": 15.965430000000001,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1220,
          "expected_yaw": 34.35,
          "expected_pitch": 0,
          "real_yaw": 16.56374,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1240,
          "expected_yaw": 34.95,
          "expected_pitch": 0,
          "real_yaw": 17.16272,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1260,
          "expected_yaw": 35.550000000000004,
          "expected_pitch": 0,
          "real_yaw": 17.76103,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1280,
          "expected_yaw": 36.150000000000006,
          "expected_pitch": 0,
          "real_yaw": 18.35934,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1300,
          "expected_yaw": 36.75000000000001,
          "expected_pitch": 0,
          "real_yaw": 18.956310000000002,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1320,
          "expected_yaw": 37.35,
          "expected_pitch": 0,
          "real_yaw": 19.55395,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1340,
          "expected_yaw": 37.95,
          "expected_pitch": 0,
          "real_yaw": 20.15092,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1360,
          "expected_yaw": 38.550000000000004,
          "expected_pitch": 0,
          "real_yaw": 20.74923,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1380,
          "expected_yaw": 39.15,
          "expected_pitch": 0,
          "real_yaw": 21.347540000000002,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1400,
          "expected_yaw": 39.75,
          "expected_pitch": 0,
          "real_yaw": 21.94652,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1420,
          "expected_yaw": 40.35,
          "expected_pitch": 0,
          "real_yaw": 22.54684,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1440,
          "expected_yaw": 40.95,
          "expected_pitch": 0,
          "real_yaw": 23.14649,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1460,
          "expected_yaw": 41.550000000000004,
          "expected_pitch": 0,
          "real_yaw": 23.74748,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1480,
          "expected_yaw": 42.150000000000006,
          "expected_pitch": 0,
          "real_yaw": 24.3478,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1500,
          "expected_yaw": 42.75,
          "expected_pitch": 0,
          "real_yaw": 24.94812,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1520,
          "expected_yaw": 43.35,
          "expected_pitch": 0,
          "real_yaw": 25.54777,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1540,
          "expected_yaw": 43.95,
          "expected_pitch": 0,
          "real_yaw": 26.14809,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1560,
          "expected_yaw": 44.550000000000004,
          "expected_pitch": 0,
          "real_yaw": 26.74774,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1580,
          "expected_yaw": 45.150000000000006,
          "expected_pitch": 0,
          "real_yaw": 27.34739,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1600,
          "expected_yaw": 45.75000000000001,
          "expected_pitch": 0,
          "real_yaw": 27.94704,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1620,
          "expected_yaw": 46.35000000000001,
          "expected_pitch": 0,
          "real_yaw": 28.54669,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1640,
          "expected_yaw": 46.95,
          "expected_pitch": 0,
          "real_yaw": 29.14701,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1660,
          "expected_yaw": 47.55,
          "expected_pitch": 0,
          "real_yaw": 29.746660000000002,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1680,
          "expected_yaw": 48.15,
          "expected_pitch": 0,
          "real_yaw": 30.346980000000002,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1700,
          "expected_yaw": 48.75,
          "expected_pitch": 0,
          "real_yaw": 30.947300000000002,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1720,
          "expected_yaw": 49.35,
          "expected_pitch": 0,
          "real_yaw": 31.546950000000002,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1740,
          "expected_yaw": 49.95,
          "expected_pitch": 0,
          "real_yaw": 32.14727,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1760,
          "expected_yaw": 50.550000000000004,
          "expected_pitch": 0,
          "real_yaw": 32.74692,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1780,
          "expected_yaw": 51.150000000000006,
          "expected_pitch": 0,
          "real_yaw": 33.34724,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1800,
          "expected_yaw": 51.75000000000001,
          "expected_pitch": 0,
          "real_yaw": 33.94689,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1820,
          "expected_yaw": 52.35,
          "expected_pitch": 0,
          "real_yaw": 34.54721,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1840,
          "expected_yaw": 52.95,
          "expected_pitch": 0,
          "real_yaw": 35.146860000000004,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1860,
          "expected_yaw": 53.550000000000004,
          "expected_pitch": 0,
          "real_yaw": 35.74718,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1880,
          "expected_yaw": 54.15,
          "expected_pitch": 0,
          "real_yaw": 36.346830000000004,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1900,
          "expected_yaw": 54.75,
          "expected_pitch": 0,
          "real_yaw": 36.94715,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1920,
          "expected_yaw": 55.35,
          "expected_pitch": 0,
          "real_yaw": 37.546800000000005,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1940,
          "expected_yaw": 55.95,
          "expected_pitch": 0,
          "real_yaw": 38.14712,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1960,
          "expected_yaw": 56.550000000000004,
          "expected_pitch": 0,
          "real_yaw": 38.74677,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 1980,
          "expected_yaw": 57.150000000000006,
          "expected_pitch": 0,
          "real_yaw": 39.34709,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2000,
          "expected_yaw": 57.75,
          "expected_pitch": 0,
          "real_yaw": 39.94741,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2020,
          "expected_yaw": 58.35,
          "expected_pitch": 0,
          "real_yaw": 40.54706,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2040,
          "expected_yaw": 58.95,
          "expected_pitch": 0,
          "real_yaw": 41.14738,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2060,
          "expected_yaw": 59.550000000000004,
          "expected_pitch": 0,
          "real_yaw": 41.74703,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2080,
          "expected_yaw": 60.150000000000006,
          "expected_pitch": 0,
          "real_yaw": 42.34735,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2100,
          "expected_yaw": 60.75000000000001,
          "expected_pitch": 0,
          "real_yaw": 42.947,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2120,
          "expected_yaw": 61.35000000000001,
          "expected_pitch": 0,
          "real_yaw": 43.54732,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2140,
          "expected_yaw": 61.95,
          "expected_pitch": 0,
          "real_yaw": 44.14697,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2160,
          "expected_yaw": 62.550000000000004,
          "expected_pitch": 0,
          "real_yaw": 44.74729,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2180,
          "expected_yaw": 63.150000000000006,
          "expected_pitch": 0,
          "real_yaw": 45.346940000000004,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2200,
          "expected_yaw": 63.75000000000001,
          "expected_pitch": 0,
          "real_yaw": 45.94726,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2220,
          "expected_yaw": 64.35000000000001,
          "expected_pitch": 0,
          "real_yaw": 46.546910000000004,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2240,
          "expected_yaw": 64.95000000000002,
          "expected_pitch": 0,
          "real_yaw": 47.14723,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2260,
          "expected_yaw": 65.55,
          "expected_pitch": 0,
          "real_yaw": 47.746880000000004,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2280,
          "expected_yaw": 66.15,
          "expected_pitch": 0,
          "real_yaw": 48.3472,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2300,
          "expected_yaw": 66.75,
          "expected_pitch": 0,
          "real_yaw": 48.946850000000005,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2320,
          "expected_yaw": 67.35,
          "expected_pitch": 0,
          "real_yaw": 49.54717,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2340,
          "expected_yaw": 67.95,
          "expected_pitch": 0,
          "real_yaw": 50.14682,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2360,
          "expected_yaw": 68.55,
          "expected_pitch": 0,
          "real_yaw": 50.74714,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2380,
          "expected_yaw": 69.15,
          "expected_pitch": 0,
          "real_yaw": 51.34679,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2400,
          "expected_yaw": 69.75,
          "expected_pitch": 0,
          "real_yaw": 51.94711,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2420,
          "expected_yaw": 70.35,
          "expected_pitch": 0,
          "real_yaw": 52.54676,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2440,
          "expected_yaw": 70.95,
          "expected_pitch": 0,
          "real_yaw": 53.14708,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2460,
          "expected_yaw": 71.55,
          "expected_pitch": 0,
          "real_yaw": 53.7474,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2480,
          "expected_yaw": 72.15,
          "expected_pitch": 0,
          "real_yaw": 54.34705,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2500,
          "expected_yaw": 72.75,
          "expected_pitch": 0,
          "real_yaw": 54.94737,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2520,
          "expected_yaw": 73.35000000000001,
          "expected_pitch": 0,
          "real_yaw": 55.54702,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2540,
          "expected_yaw": 73.95,
          "expected_pitch": 0,
          "real_yaw": 56.14734,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2560,
          "expected_yaw": 74.55000000000001,
          "expected_pitch": 0,
          "real_yaw": 56.746990000000004,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2580,
          "expected_yaw": 75.15,
          "expected_pitch": 0,
          "real_yaw": 57.34731,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2600,
          "expected_yaw": 75.75,
          "expected_pitch": 0,
          "real_yaw": 57.946960000000004,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2620,
          "expected_yaw": 76.35000000000001,
          "expected_pitch": 0,
          "real_yaw": 58.54728,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2640,
          "expected_yaw": 76.95,
          "expected_pitch": 0,
          "real_yaw": 59.146930000000005,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2660,
          "expected_yaw": 77.55000000000001,
          "expected_pitch": 0,
          "real_yaw": 59.74725,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2680,
          "expected_yaw": 78.13222222222224,
          "expected_pitch": 0,
          "real_yaw": 60.346900000000005,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2700,
          "expected_yaw": 78.6388888888889,
          "expected_pitch": 0,
          "real_yaw": 60.94722,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2720,
          "expected_yaw": 79.06555555555556,
          "expected_pitch": 0,
          "real_yaw": 61.546870000000006,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2740,
          "expected_yaw": 79.41222222222223,
          "expected_pitch": 0,
          "real_yaw": 62.14719,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2760,
          "expected_yaw": 79.67888888888889,
          "expected_pitch": 0,
          "real_yaw": 62.74684,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2780,
          "expected_yaw": 79.86555555555556,
          "expected_pitch": 0,
          "real_yaw": 63.34716,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2800,
          "expected_yaw": 79.97222222222223,
          "expected_pitch": 0,
          "real_yaw": 63.94681,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2820,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 64.54713,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2840,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 65.14678,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2860,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 65.7471,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2880,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 66.34675,
          "real_pitch": 0,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 0
        },
        {
          "t": 2900,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 66.94707,
          "real_pitch": 0,
          "cmd_yaw": 30.19573100000001,
          "cmd_pitch": 0
        },
        {
          "t": 2920,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 67.54739000000001,
          "real_pitch": 0,
          "cmd_yaw": 29.595731000000008,
          "cmd_pitch": 0
        },
        {
          "t": 2940,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 68.14704,
          "real_pitch": 0,
          "cmd_yaw": 28.995731000000006,
          "cmd_pitch": 0
        },
        {
          "t": 2960,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 68.74736,
          "real_pitch": 0,
          "cmd_yaw": 28.395731000000005,
          "cmd_pitch": 0
        },
        {
          "t": 2980,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 69.34701,
          "real_pitch": 0,
          "cmd_yaw": 27.795731000000004,
          "cmd_pitch": 0
        },
        {
          "t": 3000,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 69.94666000000001,
          "real_pitch": 0,
          "cmd_yaw": 27.195731000000002,
          "cmd_pitch": 0
        },
        {
          "t": 3020,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 70.54497,
          "real_pitch": 0,
          "cmd_yaw": 26.595731,
          "cmd_pitch": 0
        },
        {
          "t": 3040,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 71.13993,
          "real_pitch": 0,
          "cmd_yaw": 25.995731,
          "cmd_pitch": 0
        },
        {
          "t": 3060,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 71.72886,
          "real_pitch": 0,
          "cmd_yaw": 25.395730999999998,
          "cmd_pitch": 0
        },
        {
          "t": 3080,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 72.30975000000001,
          "real_pitch": 0,
          "cmd_yaw": 24.795730999999996,
          "cmd_pitch": 0
        },
        {
          "t": 3100,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 72.88126,
          "real_pitch": 0,
          "cmd_yaw": 24.195730999999995,
          "cmd_pitch": 0
        },
        {
          "t": 3120,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 73.44071,
          "real_pitch": 0,
          "cmd_yaw": 23.595730999999994,
          "cmd_pitch": 0
        },
        {
          "t": 3140,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 73.9881,
          "real_pitch": 0,
          "cmd_yaw": 22.995730999999992,
          "cmd_pitch": 0
        },
        {
          "t": 3160,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 74.52276,
          "real_pitch": 0,
          "cmd_yaw": 22.39573099999999,
          "cmd_pitch": 0
        },
        {
          "t": 3180,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 75.04469,
          "real_pitch": 0,
          "cmd_yaw": 21.79573099999999,
          "cmd_pitch": 0
        },
        {
          "t": 3200,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 75.55456000000001,
          "real_pitch": 0,
          "cmd_yaw": 21.195730999999988,
          "cmd_pitch": 0
        },
        {
          "t": 3220,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 76.05304,
          "real_pitch": 0,
          "cmd_yaw": 20.595730999999986,
          "cmd_pitch": 0
        },
        {
          "t": 3240,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 76.53946,
          "real_pitch": 0,
          "cmd_yaw": 19.995730999999985,
          "cmd_pitch": 0
        },
        {
          "t": 3260,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 77.01449000000001,
          "real_pitch": 0,
          "cmd_yaw": 19.395730999999984,
          "cmd_pitch": 0
        },
        {
          "t": 3280,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 77.4788,
          "real_pitch": 0,
          "cmd_yaw": 18.795730999999982,
          "cmd_pitch": 0
        },
        {
          "t": 3300,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 77.93105,
          "real_pitch": 0,
          "cmd_yaw": 18.19573099999998,
          "cmd_pitch": 0
        },
        {
          "t": 3320,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 78.37258,
          "real_pitch": 0,
          "cmd_yaw": 17.59573099999998,
          "cmd_pitch": 0
        },
        {
          "t": 3340,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 78.80138000000001,
          "real_pitch": 0,
          "cmd_yaw": 16.995730999999978,
          "cmd_pitch": 0
        },
        {
          "t": 3360,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 79.21879,
          "real_pitch": 0,
          "cmd_yaw": 16.39573099999998,
          "cmd_pitch": 0
        },
        {
          "t": 3380,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 79.62347,
          "real_pitch": 0,
          "cmd_yaw": 15.79573099999998,
          "cmd_pitch": 0
        },
        {
          "t": 3400,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.01609,
          "real_pitch": 0,
          "cmd_yaw": 15.19573099999998,
          "cmd_pitch": 0
        },
        {
          "t": 3420,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.39732000000001,
          "real_pitch": 0,
          "cmd_yaw": 14.595730999999981,
          "cmd_pitch": 0
        },
        {
          "t": 3440,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.76582,
          "real_pitch": 0,
          "cmd_yaw": 13.995730999999981,
          "cmd_pitch": 0
        },
        {
          "t": 3460,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 81.12226,
          "real_pitch": 0,
          "cmd_yaw": 13.395730999999982,
          "cmd_pitch": 0
        },
        {
          "t": 3480,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 81.46664,
          "real_pitch": 0,
          "cmd_yaw": 12.795730999999982,
          "cmd_pitch": 0
        },
        {
          "t": 3500,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 81.79896000000001,
          "real_pitch": 0,
          "cmd_yaw": 12.195730999999983,
          "cmd_pitch": 0
        },
        {
          "t": 3520,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 82.11989,
          "real_pitch": 0,
          "cmd_yaw": 11.595730999999983,
          "cmd_pitch": 0
        },
        {
          "t": 3540,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 82.42876,
          "real_pitch": 0,
          "cmd_yaw": 10.995730999999983,
          "cmd_pitch": 0
        },
        {
          "t": 3560,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 82.72557,
          "real_pitch": 0,
          "cmd_yaw": 10.395730999999984,
          "cmd_pitch": 0
        },
        {
          "t": 3580,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 83.01032000000001,
          "real_pitch": 0,
          "cmd_yaw": 9.795730999999984,
          "cmd_pitch": 0
        },
        {
          "t": 3600,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 83.28301,
          "real_pitch": 0,
          "cmd_yaw": 9.195730999999984,
          "cmd_pitch": 0
        },
        {
          "t": 3620,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 83.54364,
          "real_pitch": 0,
          "cmd_yaw": 8.595730999999985,
          "cmd_pitch": 0
        },
        {
          "t": 3640,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 83.79288,
          "real_pitch": 0,
          "cmd_yaw": 7.995730999999985,
          "cmd_pitch": 0
        },
        {
          "t": 3660,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 84.02939,
          "real_pitch": 0,
          "cmd_yaw": 7.395730999999985,
          "cmd_pitch": 0
        },
        {
          "t": 3680,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 84.25384,
          "real_pitch": 0,
          "cmd_yaw": 6.795730999999986,
          "cmd_pitch": 0
        },
        {
          "t": 3700,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 84.46690000000001,
          "real_pitch": 0,
          "cmd_yaw": 6.195730999999986,
          "cmd_pitch": 0
        },
        {
          "t": 3720,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 84.66723,
          "real_pitch": 0,
          "cmd_yaw": 5.5957309999999865,
          "cmd_pitch": 0
        },
        {
          "t": 3740,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 84.85617,
          "real_pitch": 0,
          "cmd_yaw": 4.995730999999987,
          "cmd_pitch": 0
        },
        {
          "t": 3760,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 85.03305,
          "real_pitch": 0,
          "cmd_yaw": 4.395730999999986,
          "cmd_pitch": 0
        },
        {
          "t": 3780,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 85.19787000000001,
          "real_pitch": 0,
          "cmd_yaw": 3.795730999999986,
          "cmd_pitch": 0
        },
        {
          "t": 3800,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 85.35063000000001,
          "real_pitch": 0,
          "cmd_yaw": 3.195730999999986,
          "cmd_pitch": 0
        },
        {
          "t": 3820,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 85.49133,
          "real_pitch": 0,
          "cmd_yaw": 2.595730999999986,
          "cmd_pitch": 0
        },
        {
          "t": 3840,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 85.61997000000001,
          "real_pitch": 0,
          "cmd_yaw": 1.995730999999986,
          "cmd_pitch": 0
        },
        {
          "t": 3860,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 85.73655000000001,
          "real_pitch": 0,
          "cmd_yaw": 1.395730999999986,
          "cmd_pitch": 0
        },
        {
          "t": 3880,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 85.84174,
          "real_pitch": 0,
          "cmd_yaw": 0.7957309999999861,
          "cmd_pitch": 0
        },
        {
          "t": 3900,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 85.9342,
          "real_pitch": 0,
          "cmd_yaw": 0.1957309999999861,
          "cmd_pitch": 0
        },
        {
          "t": 3920,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 86.01527,
          "real_pitch": 0,
          "cmd_yaw": -0.40426900000001387,
          "cmd_pitch": 0
        },
        {
          "t": 3940,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 86.08361000000001,
          "real_pitch": 0,
          "cmd_yaw": -1.004269000000014,
          "cmd_pitch": 0
        },
        {
          "t": 3960,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 86.14056000000001,
          "real_pitch": 0,
          "cmd_yaw": -1.6042690000000142,
          "cmd_pitch": 0
        },
        {
          "t": 3980,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 86.18545,
          "real_pitch": 0,
          "cmd_yaw": -2.2042690000000142,
          "cmd_pitch": 0
        },
        {
          "t": 4000,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 86.21828000000001,
          "real_pitch": 0,
          "cmd_yaw": -2.8042690000000143,
          "cmd_pitch": 0
        },
        {
          "t": 4020,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 86.23905,
          "real_pitch": 0,
          "cmd_yaw": -3.404269000000014,
          "cmd_pitch": 0
        },
        {
          "t": 4040,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 86.24776,
          "real_pitch": 0,
          "cmd_yaw": -4.004269000000013,
          "cmd_pitch": 0
        },
        {
          "t": 4060,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 86.24441,
          "real_pitch": 0,
          "cmd_yaw": -4.604269000000013,
          "cmd_pitch": 0
        },
        {
          "t": 4080,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 86.229,
          "real_pitch": 0,
          "cmd_yaw": -5.2042690000000125,
          "cmd_pitch": 0
        },
        {
          "t": 4100,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 86.20153,
          "real_pitch": 0,
          "cmd_yaw": -5.804269000000012,
          "cmd_pitch": 0
        },
        {
          "t": 4120,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 86.16267,
          "real_pitch": 0,
          "cmd_yaw": -6.404269000000012,
          "cmd_pitch": 0
        },
        {
          "t": 4140,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 86.11108,
          "real_pitch": 0,
          "cmd_yaw": -7.004269000000011,
          "cmd_pitch": 0
        },
        {
          "t": 4160,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 86.0481,
          "real_pitch": 0,
          "cmd_yaw": -7.604269000000011,
          "cmd_pitch": 0
        },
        {
          "t": 4180,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 85.97306,
          "real_pitch": 0,
          "cmd_yaw": -8.20426900000001,
          "cmd_pitch": 0
        },
        {
          "t": 4200,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 85.88529,
          "real_pitch": 0,
          "cmd_yaw": -8.80426900000001,
          "cmd_pitch": 0
        },
        {
          "t": 4220,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 85.78613,
          "real_pitch": 0,
          "cmd_yaw": -9.40426900000001,
          "cmd_pitch": 0
        },
        {
          "t": 4240,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 85.67491,
          "real_pitch": 0,
          "cmd_yaw": -10.00426900000001,
          "cmd_pitch": 0
        },
        {
          "t": 4260,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 85.55163,
          "real_pitch": 0,
          "cmd_yaw": -10.055368999999976,
          "cmd_pitch": 0
        },
        {
          "t": 4280,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 85.41629,
          "real_pitch": 0,
          "cmd_yaw": -9.736449000000041,
          "cmd_pitch": 0
        },
        {
          "t": 4300,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 85.26956,
          "real_pitch": 0,
          "cmd_yaw": -9.39340900000001,
          "cmd_pitch": 0
        },
        {
          "t": 4320,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 85.1101,
          "real_pitch": 0,
          "cmd_yaw": -9.031608999999966,
          "cmd_pitch": 0
        },
        {
          "t": 4340,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 84.93858,
          "real_pitch": 0,
          "cmd_yaw": -8.63630900000003,
          "cmd_pitch": 0
        },
        {
          "t": 4360,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 84.75567000000001,
          "real_pitch": 0,
          "cmd_yaw": -8.220908999999997,
          "cmd_pitch": 0
        },
        {
          "t": 4380,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 84.56338000000001,
          "real_pitch": 0,
          "cmd_yaw": -7.7867490000000625,
          "cmd_pitch": 0
        },
        {
          "t": 4400,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 84.36305,
          "real_pitch": 0,
          "cmd_yaw": -7.345889000000019,
          "cmd_pitch": 0
        },
        {
          "t": 4420,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 84.15937000000001,
          "real_pitch": 0,
          "cmd_yaw": -6.896988999999953,
          "cmd_pitch": 0
        },
        {
          "t": 4440,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 83.95569,
          "real_pitch": 0,
          "cmd_yaw": -6.469529000000071,
          "cmd_pitch": 0
        },
        {
          "t": 4460,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 83.75536,
          "real_pitch": 0,
          "cmd_yaw": -6.062168999999974,
          "cmd_pitch": 0
        },
        {
          "t": 4480,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 83.56173,
          "real_pitch": 0,
          "cmd_yaw": -5.681608999999943,
          "cmd_pitch": 0
        },
        {
          "t": 4500,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 83.37547,
          "real_pitch": 0,
          "cmd_yaw": -5.334549000000001,
          "cmd_pitch": 0
        },
        {
          "t": 4520,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 83.19859,
          "real_pitch": 0,
          "cmd_yaw": -5.006249000000073,
          "cmd_pitch": 0
        },
        {
          "t": 4540,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 83.03109,
          "real_pitch": 0,
          "cmd_yaw": -4.708768999999924,
          "cmd_pitch": 0
        },
        {
          "t": 4560,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 82.87230000000001,
          "real_pitch": 0,
          "cmd_yaw": -4.430049000000073,
          "cmd_pitch": 0
        },
        {
          "t": 4580,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 82.72222000000001,
          "real_pitch": 0,
          "cmd_yaw": -4.164729000000042,
          "cmd_pitch": 0
        },
        {
          "t": 4600,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 82.57951,
          "real_pitch": 0,
          "cmd_yaw": -3.9168289999999986,
          "cmd_pitch": 0
        },
        {
          "t": 4620,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 82.44417,
          "real_pitch": 0,
          "cmd_yaw": -3.6756289999999496,
          "cmd_pitch": 0
        },
        {
          "t": 4640,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 82.31553000000001,
          "real_pitch": 0,
          "cmd_yaw": -3.4491690000000035,
          "cmd_pitch": 0
        },
        {
          "t": 4660,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 82.19359,
          "real_pitch": 0,
          "cmd_yaw": -3.232089000000079,
          "cmd_pitch": 0
        },
        {
          "t": 4680,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 82.07701,
          "real_pitch": 0,
          "cmd_yaw": -3.0284089999999453,
          "cmd_pitch": 0
        },
        {
          "t": 4700,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 81.96646,
          "real_pitch": 0,
          "cmd_yaw": -2.8274090000000087,
          "cmd_pitch": 0
        },
        {
          "t": 4720,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 81.86127,
          "real_pitch": 0,
          "cmd_yaw": -2.642488999999975,
          "cmd_pitch": 0
        },
        {
          "t": 4740,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 81.76211,
          "real_pitch": 0,
          "cmd_yaw": -2.46426900000005,
          "cmd_pitch": 0
        },
        {
          "t": 4760,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 81.66764,
          "real_pitch": 0,
          "cmd_yaw": -2.302129000000028,
          "cmd_pitch": 0
        },
        {
          "t": 4780,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 81.57853,
          "real_pitch": 0,
          "cmd_yaw": -2.1413290000000047,
          "cmd_pitch": 0
        },
        {
          "t": 4800,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 81.49411,
          "real_pitch": 0,
          "cmd_yaw": -1.9952689999999706,
          "cmd_pitch": 0
        },
        {
          "t": 4820,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 81.41438000000001,
          "real_pitch": 0,
          "cmd_yaw": -1.8545690000000463,
          "cmd_pitch": 0
        },
        {
          "t": 4840,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 81.33867000000001,
          "real_pitch": 0,
          "cmd_yaw": -1.7232490000000298,
          "cmd_pitch": 0
        },
        {
          "t": 4860,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 81.26765,
          "real_pitch": 0,
          "cmd_yaw": -1.5959490000000103,
          "cmd_pitch": 0
        },
        {
          "t": 4880,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 81.19998,
          "real_pitch": 0,
          "cmd_yaw": -1.4820489999999809,
          "cmd_pitch": 0
        },
        {
          "t": 4900,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 81.13566,
          "real_pitch": 0,
          "cmd_yaw": -1.3668089999999524,
          "cmd_pitch": 0
        },
        {
          "t": 4920,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 81.07536,
          "real_pitch": 0,
          "cmd_yaw": -1.2582690000000327,
          "cmd_pitch": 0
        },
        {
          "t": 4940,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 81.01774,
          "real_pitch": 0,
          "cmd_yaw": -1.1617890000000188,
          "cmd_pitch": 0
        },
        {
          "t": 4960,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.96347,
          "real_pitch": 0,
          "cmd_yaw": -1.062629000000007,
          "cmd_pitch": 0
        },
        {
          "t": 4980,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.91188,
          "real_pitch": 0,
          "cmd_yaw": -0.974188999999987,
          "cmd_pitch": 0
        },
        {
          "t": 5000,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.86297,
          "real_pitch": 0,
          "cmd_yaw": -0.8870889999999662,
          "cmd_pitch": 0
        },
        {
          "t": 5020,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.81674,
          "real_pitch": 0,
          "cmd_yaw": -0.805349000000055,
          "cmd_pitch": 0
        },
        {
          "t": 5040,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.77319,
          "real_pitch": 0,
          "cmd_yaw": -0.728968999999941,
          "cmd_pitch": 0
        },
        {
          "t": 5060,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.73165,
          "real_pitch": 0,
          "cmd_yaw": -0.657949000000022,
          "cmd_pitch": 0
        },
        {
          "t": 5080,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.69279,
          "real_pitch": 0,
          "cmd_yaw": -0.5869290000000177,
          "cmd_pitch": 0
        },
        {
          "t": 5100,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.65594,
          "real_pitch": 0,
          "cmd_yaw": -0.5252890000000064,
          "cmd_pitch": 0
        },
        {
          "t": 5120,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.62043,
          "real_pitch": 0,
          "cmd_yaw": -0.4636489999999952,
          "cmd_pitch": 0
        },
        {
          "t": 5140,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.58760000000001,
          "real_pitch": 0,
          "cmd_yaw": -0.40066899999998495,
          "cmd_pitch": 0
        },
        {
          "t": 5160,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.55611,
          "real_pitch": 0,
          "cmd_yaw": -0.3510890000000785,
          "cmd_pitch": 0
        },
        {
          "t": 5180,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.52663,
          "real_pitch": 0,
          "cmd_yaw": -0.296148999999977,
          "cmd_pitch": 0
        },
        {
          "t": 5200,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.49849,
          "real_pitch": 0,
          "cmd_yaw": -0.24924899999995487,
          "cmd_pitch": 0
        },
        {
          "t": 5220,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.47169000000001,
          "real_pitch": 0,
          "cmd_yaw": -0.2010090000000474,
          "cmd_pitch": 0
        },
        {
          "t": 5240,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.44623,
          "real_pitch": 0,
          "cmd_yaw": -0.15544900000005268,
          "cmd_pitch": 0
        },
        {
          "t": 5260,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.42278,
          "real_pitch": 0,
          "cmd_yaw": -0.1125689999999423,
          "cmd_pitch": 0
        },
        {
          "t": 5280,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.4,
          "real_pitch": 0,
          "cmd_yaw": -0.07772900000002492,
          "cmd_pitch": 0
        },
        {
          "t": 5300,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.37856000000001,
          "real_pitch": 0,
          "cmd_yaw": -0.03618900000002723,
          "cmd_pitch": 0
        },
        {
          "t": 5320,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.35846000000001,
          "real_pitch": 0,
          "cmd_yaw": -0.0013490000000245805,
          "cmd_pitch": 0
        },
        {
          "t": 5340,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.33903000000001,
          "real_pitch": 0,
          "cmd_yaw": 0.03081099999998005,
          "cmd_pitch": 0
        },
        {
          "t": 5360,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.32094000000001,
          "real_pitch": 0,
          "cmd_yaw": 0.0656509999999827,
          "cmd_pitch": 0
        },
        {
          "t": 5380,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.30419,
          "real_pitch": 0,
          "cmd_yaw": 0.0937909999999903,
          "cmd_pitch": 0
        },
        {
          "t": 5400,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.28744,
          "real_pitch": 0,
          "cmd_yaw": 0.11925099999999988,
          "cmd_pitch": 0
        },
        {
          "t": 5420,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.27203,
          "real_pitch": 0,
          "cmd_yaw": 0.15275100000000352,
          "cmd_pitch": 0
        },
        {
          "t": 5440,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.25796,
          "real_pitch": 0,
          "cmd_yaw": 0.1755310000000151,
          "cmd_pitch": 0
        },
        {
          "t": 5460,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.24389000000001,
          "real_pitch": 0,
          "cmd_yaw": 0.19563100000002864,
          "cmd_pitch": 0
        },
        {
          "t": 5480,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.23116,
          "real_pitch": 0,
          "cmd_yaw": 0.22377099999992256,
          "cmd_pitch": 0
        },
        {
          "t": 5500,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.21843,
          "real_pitch": 0,
          "cmd_yaw": 0.24119100000002336,
          "cmd_pitch": 0
        },
        {
          "t": 5520,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.20704,
          "real_pitch": 0,
          "cmd_yaw": 0.26665100000003295,
          "cmd_pitch": 0
        },
        {
          "t": 5540,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.19565,
          "real_pitch": 0,
          "cmd_yaw": 0.2813909999999368,
          "cmd_pitch": 0
        },
        {
          "t": 5560,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.18560000000001,
          "real_pitch": 0,
          "cmd_yaw": 0.3041710000000336,
          "cmd_pitch": 0
        },
        {
          "t": 5580,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.17555,
          "real_pitch": 0,
          "cmd_yaw": 0.3162309999999394,
          "cmd_pitch": 0
        },
        {
          "t": 5600,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.16617000000001,
          "real_pitch": 0,
          "cmd_yaw": 0.33633100000003824,
          "cmd_pitch": 0
        },
        {
          "t": 5620,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.15746,
          "real_pitch": 0,
          "cmd_yaw": 0.35107099999994207,
          "cmd_pitch": 0
        },
        {
          "t": 5640,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.14875,
          "real_pitch": 0,
          "cmd_yaw": 0.36447100000004584,
          "cmd_pitch": 0
        },
        {
          "t": 5660,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.14071,
          "real_pitch": 0,
          "cmd_yaw": 0.3818909999999477,
          "cmd_pitch": 0
        },
        {
          "t": 5680,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.13334,
          "real_pitch": 0,
          "cmd_yaw": 0.39395100000005245,
          "cmd_pitch": 0
        },
        {
          "t": 5700,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.12597000000001,
          "real_pitch": 0,
          "cmd_yaw": 0.40467099999995926,
          "cmd_pitch": 0
        },
        {
          "t": 5720,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.11927,
          "real_pitch": 0,
          "cmd_yaw": 0.41941099999994835,
          "cmd_pitch": 0
        },
        {
          "t": 5740,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.11324,
          "real_pitch": 0,
          "cmd_yaw": 0.4287910000000551,
          "cmd_pitch": 0
        },
        {
          "t": 5760,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.10721000000001,
          "real_pitch": 0,
          "cmd_yaw": 0.4368309999999639,
          "cmd_pitch": 0
        },
        {
          "t": 5780,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.10118,
          "real_pitch": 0,
          "cmd_yaw": 0.44889099999995496,
          "cmd_pitch": 0
        },
        {
          "t": 5800,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.09582,
          "real_pitch": 0,
          "cmd_yaw": 0.46095100000005973,
          "cmd_pitch": 0
        },
        {
          "t": 5820,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.09113,
          "real_pitch": 0,
          "cmd_yaw": 0.4676509999999695,
          "cmd_pitch": 0
        },
        {
          "t": 5840,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.08577,
          "real_pitch": 0,
          "cmd_yaw": 0.47301099999996554,
          "cmd_pitch": 0
        },
        {
          "t": 5860,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.08108,
          "real_pitch": 0,
          "cmd_yaw": 0.4877510000000683,
          "cmd_pitch": 0
        },
        {
          "t": 5880,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.07706,
          "real_pitch": 0,
          "cmd_yaw": 0.4931109999999791,
          "cmd_pitch": 0
        },
        {
          "t": 5900,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.07304,
          "real_pitch": 0,
          "cmd_yaw": 0.4971309999999761,
          "cmd_pitch": 0
        },
        {
          "t": 5920,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.06902000000001,
          "real_pitch": 0,
          "cmd_yaw": 0.5051709999999702,
          "cmd_pitch": 0
        },
        {
          "t": 5940,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.06567,
          "real_pitch": 0,
          "cmd_yaw": 0.5132109999999642,
          "cmd_pitch": 0
        },
        {
          "t": 5960,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.06165,
          "real_pitch": 0,
          "cmd_yaw": 0.5158910000000759,
          "cmd_pitch": 0
        },
        {
          "t": 5980,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.0583,
          "real_pitch": 0,
          "cmd_yaw": 0.5279509999999817,
          "cmd_pitch": 0
        },
        {
          "t": 6000,
          "expected_yaw": 80,
          "expected_pitch": 0,
          "real_yaw": 80.05562,
          "real_pitch": 0,
          "cmd_yaw": 0.5306309999999798,
          "cmd_pitch": 0
        }
      ]
    },
    {
      "id": "d30_diag_pred",
      "name": "30° диагональ · кандидат ff_lead_pred",
      "cfg": {
        "stepDeg": 30,
        "diagonal": true,
        "controlLaw": "ff_lead_pred",
        "leadMs": 300,
        "durationMs": 6000
      },
      "notes": "Кандидат закона управления (опция R25), НЕ утверждённое исправление.",
      "metrics": {
        "overshootX": 1.50206,
        "overshootZ": 1.01899,
        "finalErrX": 0.00008,
        "finalErrZ": 0.00008,
        "cmdFlip": 3,
        "TV": 126.27918,
        "maxDeviationFromLine": 0.607836,
        "deviationAtMs": 1120,
        "numberOfZSignChanges": 2,
        "settleMs": 3140,
        "T_phys": 1331
      },
      "theory": {
        "T_min": 1331,
        "T_move": 1150,
        "deadTimeMs": 181,
        "regime": "trapezoid",
        "a_eff": 200,
        "platform": "rk3588_mali"
      },
      "samples": [
        {
          "t": 0,
          "expected_yaw": 0,
          "expected_pitch": 0,
          "real_yaw": -0.01273,
          "real_pitch": 0.006030000000000001,
          "cmd_yaw": 0.627131,
          "cmd_pitch": -0.307684
        },
        {
          "t": 20,
          "expected_yaw": 0.04,
          "expected_pitch": 0.04,
          "real_yaw": -0.02479,
          "real_pitch": 0.012060000000000001,
          "cmd_yaw": 0.728971,
          "cmd_pitch": -0.355924
        },
        {
          "t": 40,
          "expected_yaw": 0.16,
          "expected_pitch": 0.16,
          "real_yaw": -0.03752,
          "real_pitch": 0.01876,
          "cmd_yaw": 0.749071,
          "cmd_pitch": -0.3679839999999999
        },
        {
          "t": 60,
          "expected_yaw": 0.36,
          "expected_pitch": 0.36,
          "real_yaw": -0.05025,
          "real_pitch": 0.02479,
          "cmd_yaw": 0.778551,
          "cmd_pitch": -0.3854040000000001
        },
        {
          "t": 80,
          "expected_yaw": 0.64,
          "expected_pitch": 0.64,
          "real_yaw": -0.06298000000000001,
          "real_pitch": 0.03082,
          "cmd_yaw": 0.9524408705420002,
          "cmd_pitch": -0.39344399999999985
        },
        {
          "t": 100,
          "expected_yaw": 1,
          "expected_pitch": 1,
          "real_yaw": -0.07437,
          "real_pitch": 0.03685,
          "cmd_yaw": 1.552440870542,
          "cmd_pitch": -0.4055039999999998
        },
        {
          "t": 120,
          "expected_yaw": 1.44,
          "expected_pitch": 1.44,
          "real_yaw": -0.08509,
          "real_pitch": 0.04154,
          "cmd_yaw": 2.152440870542,
          "cmd_pitch": 0.026343141996082453
        },
        {
          "t": 140,
          "expected_yaw": 1.9600000000000004,
          "expected_pitch": 1.9600000000000004,
          "real_yaw": -0.09313,
          "real_pitch": 0.04556,
          "cmd_yaw": 2.7524408705420003,
          "cmd_pitch": 0.6263431419960823
        },
        {
          "t": 160,
          "expected_yaw": 2.5500000000000003,
          "expected_pitch": 2.5500000000000003,
          "real_yaw": -0.09849000000000001,
          "real_pitch": 0.048240000000000005,
          "cmd_yaw": 3.3524408705420004,
          "cmd_pitch": 1.2263431419960824
        },
        {
          "t": 180,
          "expected_yaw": 3.15,
          "expected_pitch": 3.15,
          "real_yaw": -0.1005,
          "real_pitch": 0.04958,
          "cmd_yaw": 3.9524408705420004,
          "cmd_pitch": 1.8263431419960825
        },
        {
          "t": 200,
          "expected_yaw": 3.7500000000000004,
          "expected_pitch": 3.7500000000000004,
          "real_yaw": -0.09916,
          "real_pitch": 0.04891,
          "cmd_yaw": 4.552440870542001,
          "cmd_pitch": 2.4263431419960826
        },
        {
          "t": 220,
          "expected_yaw": 4.35,
          "expected_pitch": 4.35,
          "real_yaw": -0.09313,
          "real_pitch": 0.048240000000000005,
          "cmd_yaw": 5.152440870542001,
          "cmd_pitch": 3.0263431419960827
        },
        {
          "t": 240,
          "expected_yaw": 4.949999999999999,
          "expected_pitch": 4.949999999999999,
          "real_yaw": -0.08174000000000001,
          "real_pitch": 0.048240000000000005,
          "cmd_yaw": 5.752440870542,
          "cmd_pitch": 3.6263431419960828
        },
        {
          "t": 260,
          "expected_yaw": 5.550000000000001,
          "expected_pitch": 5.550000000000001,
          "real_yaw": -0.06298000000000001,
          "real_pitch": 0.051590000000000004,
          "cmd_yaw": 6.352440870542,
          "cmd_pitch": 4.226343141996082
        },
        {
          "t": 280,
          "expected_yaw": 6.15,
          "expected_pitch": 6.15,
          "real_yaw": -0.03484,
          "real_pitch": 0.0603,
          "cmd_yaw": 6.9524408705419996,
          "cmd_pitch": 4.826343141996082
        },
        {
          "t": 300,
          "expected_yaw": 6.75,
          "expected_pitch": 6.75,
          "real_yaw": 0.00335,
          "real_pitch": 0.07705000000000001,
          "cmd_yaw": 7.552440870541999,
          "cmd_pitch": 5.426343141996082
        },
        {
          "t": 320,
          "expected_yaw": 7.3500000000000005,
          "expected_pitch": 7.3500000000000005,
          "real_yaw": 0.0536,
          "real_pitch": 0.10385,
          "cmd_yaw": 8.152440870541998,
          "cmd_pitch": 6.026343141996081
        },
        {
          "t": 340,
          "expected_yaw": 7.950000000000001,
          "expected_pitch": 7.950000000000001,
          "real_yaw": 0.11591,
          "real_pitch": 0.14271,
          "cmd_yaw": 8.752440870542,
          "cmd_pitch": 6.626343141996081
        },
        {
          "t": 360,
          "expected_yaw": 8.55,
          "expected_pitch": 8.55,
          "real_yaw": 0.19028,
          "real_pitch": 0.19363,
          "cmd_yaw": 9.352440870541999,
          "cmd_pitch": 7.226343141996081
        },
        {
          "t": 380,
          "expected_yaw": 9.15,
          "expected_pitch": 9.15,
          "real_yaw": 0.27738,
          "real_pitch": 0.25728,
          "cmd_yaw": 9.952440870541999,
          "cmd_pitch": 7.82634314199608
        },
        {
          "t": 400,
          "expected_yaw": 9.75,
          "expected_pitch": 9.75,
          "real_yaw": 0.37654,
          "real_pitch": 0.33366,
          "cmd_yaw": 10.552440870541998,
          "cmd_pitch": 8.42634314199608
        },
        {
          "t": 420,
          "expected_yaw": 10.350000000000001,
          "expected_pitch": 10.350000000000001,
          "real_yaw": 0.48776,
          "real_pitch": 0.42210000000000003,
          "cmd_yaw": 11.152440870541998,
          "cmd_pitch": 9.02634314199608
        },
        {
          "t": 440,
          "expected_yaw": 10.950000000000001,
          "expected_pitch": 10.950000000000001,
          "real_yaw": 0.61037,
          "real_pitch": 0.5226000000000001,
          "cmd_yaw": 11.752440870541998,
          "cmd_pitch": 9.62634314199608
        },
        {
          "t": 460,
          "expected_yaw": 11.55,
          "expected_pitch": 11.55,
          "real_yaw": 0.74437,
          "real_pitch": 0.63382,
          "cmd_yaw": 12.352440870541997,
          "cmd_pitch": 10.226343141996079
        },
        {
          "t": 480,
          "expected_yaw": 12.149999999999999,
          "expected_pitch": 12.149999999999999,
          "real_yaw": 0.89043,
          "real_pitch": 0.75643,
          "cmd_yaw": 12.952440870541997,
          "cmd_pitch": 10.826343141996079
        },
        {
          "t": 500,
          "expected_yaw": 12.75,
          "expected_pitch": 12.75,
          "real_yaw": 1.0478800000000001,
          "real_pitch": 0.89043,
          "cmd_yaw": 13.552440870541997,
          "cmd_pitch": 11.426343141996078
        },
        {
          "t": 520,
          "expected_yaw": 13.35,
          "expected_pitch": 13.35,
          "real_yaw": 1.21672,
          "real_pitch": 1.03582,
          "cmd_yaw": 14.152440870541996,
          "cmd_pitch": 12.026343141996078
        },
        {
          "t": 540,
          "expected_yaw": 13.950000000000001,
          "expected_pitch": 13.950000000000001,
          "real_yaw": 1.39762,
          "real_pitch": 1.1926,
          "cmd_yaw": 14.752440870541996,
          "cmd_pitch": 12.626343141996077
        },
        {
          "t": 560,
          "expected_yaw": 14.55,
          "expected_pitch": 14.55,
          "real_yaw": 1.59058,
          "real_pitch": 1.36144,
          "cmd_yaw": 15.352440870541995,
          "cmd_pitch": 13.226343141996077
        },
        {
          "t": 580,
          "expected_yaw": 15.149999999999999,
          "expected_pitch": 15.149999999999999,
          "real_yaw": 1.7956,
          "real_pitch": 1.54301,
          "cmd_yaw": 15.952440870541995,
          "cmd_pitch": 13.826343141996077
        },
        {
          "t": 600,
          "expected_yaw": 15.749999999999998,
          "expected_pitch": 15.749999999999998,
          "real_yaw": 2.01268,
          "real_pitch": 1.73597,
          "cmd_yaw": 16.552440870541993,
          "cmd_pitch": 14.426343141996076
        },
        {
          "t": 620,
          "expected_yaw": 16.35,
          "expected_pitch": 16.35,
          "real_yaw": 2.24182,
          "real_pitch": 1.94099,
          "cmd_yaw": 17.152440870541994,
          "cmd_pitch": 15.026343141996076
        },
        {
          "t": 640,
          "expected_yaw": 16.95,
          "expected_pitch": 16.95,
          "real_yaw": 2.4830200000000002,
          "real_pitch": 2.15874,
          "cmd_yaw": 17.752440870541996,
          "cmd_pitch": 15.626343141996076
        },
        {
          "t": 660,
          "expected_yaw": 17.55,
          "expected_pitch": 17.55,
          "real_yaw": 2.7362800000000003,
          "real_pitch": 2.38788,
          "cmd_yaw": 18.352440870541997,
          "cmd_pitch": 16.22634314199608
        },
        {
          "t": 680,
          "expected_yaw": 18.15,
          "expected_pitch": 18.15,
          "real_yaw": 3.0016000000000003,
          "real_pitch": 2.62975,
          "cmd_yaw": 18.952440870542,
          "cmd_pitch": 16.82634314199608
        },
        {
          "t": 700,
          "expected_yaw": 18.749999999999996,
          "expected_pitch": 18.749999999999996,
          "real_yaw": 3.2783100000000003,
          "real_pitch": 2.88301,
          "cmd_yaw": 19.552440870542,
          "cmd_pitch": 17.42634314199608
        },
        {
          "t": 720,
          "expected_yaw": 19.349999999999998,
          "expected_pitch": 19.349999999999998,
          "real_yaw": 3.56775,
          "real_pitch": 3.14833,
          "cmd_yaw": 20.152440870542,
          "cmd_pitch": 18.026343141996083
        },
        {
          "t": 740,
          "expected_yaw": 19.95,
          "expected_pitch": 19.95,
          "real_yaw": 3.86925,
          "real_pitch": 3.42571,
          "cmd_yaw": 20.752440870542003,
          "cmd_pitch": 18.626343141996085
        },
        {
          "t": 760,
          "expected_yaw": 20.55,
          "expected_pitch": 20.55,
          "real_yaw": 4.18214,
          "real_pitch": 3.71515,
          "cmd_yaw": 21.352440870542004,
          "cmd_pitch": 19.226343141996086
        },
        {
          "t": 780,
          "expected_yaw": 21.15,
          "expected_pitch": 21.15,
          "real_yaw": 4.50709,
          "real_pitch": 4.01665,
          "cmd_yaw": 21.952440870542006,
          "cmd_pitch": 19.826343141996087
        },
        {
          "t": 800,
          "expected_yaw": 21.75,
          "expected_pitch": 21.75,
          "real_yaw": 4.8441,
          "real_pitch": 4.32954,
          "cmd_yaw": 22.552440870542007,
          "cmd_pitch": 20.42634314199609
        },
        {
          "t": 820,
          "expected_yaw": 22.349999999999998,
          "expected_pitch": 22.349999999999998,
          "real_yaw": 5.19317,
          "real_pitch": 4.65516,
          "cmd_yaw": 23.15244087054201,
          "cmd_pitch": 21.02634314199609
        },
        {
          "t": 840,
          "expected_yaw": 22.95,
          "expected_pitch": 22.95,
          "real_yaw": 5.5543000000000005,
          "real_pitch": 4.99217,
          "cmd_yaw": 23.75244087054201,
          "cmd_pitch": 21.62634314199609
        },
        {
          "t": 860,
          "expected_yaw": 23.549999999999997,
          "expected_pitch": 23.549999999999997,
          "real_yaw": 5.927490000000001,
          "real_pitch": 5.34124,
          "cmd_yaw": 24.35244087054201,
          "cmd_pitch": 22.226343141996093
        },
        {
          "t": 880,
          "expected_yaw": 24.15,
          "expected_pitch": 24.15,
          "real_yaw": 6.31274,
          "real_pitch": 5.7030400000000006,
          "cmd_yaw": 24.952440870542013,
          "cmd_pitch": 22.826343141996094
        },
        {
          "t": 900,
          "expected_yaw": 24.75,
          "expected_pitch": 24.75,
          "real_yaw": 6.71005,
          "real_pitch": 6.07623,
          "cmd_yaw": 25.552440870542014,
          "cmd_pitch": 23.426343141996096
        },
        {
          "t": 920,
          "expected_yaw": 25.35,
          "expected_pitch": 25.35,
          "real_yaw": 7.11875,
          "real_pitch": 6.46148,
          "cmd_yaw": 26.152440870542016,
          "cmd_pitch": 24.026343141996097
        },
        {
          "t": 940,
          "expected_yaw": 25.95,
          "expected_pitch": 25.95,
          "real_yaw": 7.54018,
          "real_pitch": 6.85879,
          "cmd_yaw": 26.752440870542017,
          "cmd_pitch": 24.6263431419961
        },
        {
          "t": 960,
          "expected_yaw": 26.549999999999997,
          "expected_pitch": 26.549999999999997,
          "real_yaw": 7.973,
          "real_pitch": 7.26816,
          "cmd_yaw": 26.152440870542016,
          "cmd_pitch": 25.2263431419961
        },
        {
          "t": 980,
          "expected_yaw": 27.15,
          "expected_pitch": 27.15,
          "real_yaw": 8.41855,
          "real_pitch": 7.68959,
          "cmd_yaw": 25.552440870542014,
          "cmd_pitch": 25.659775999999983
        },
        {
          "t": 1000,
          "expected_yaw": 27.750000000000004,
          "expected_pitch": 27.750000000000004,
          "real_yaw": 8.875490000000001,
          "real_pitch": 8.12241,
          "cmd_yaw": 24.952440870542013,
          "cmd_pitch": 25.05977599999998
        },
        {
          "t": 1020,
          "expected_yaw": 28.310000000000002,
          "expected_pitch": 28.310000000000002,
          "real_yaw": 9.34449,
          "real_pitch": 8.567960000000001,
          "cmd_yaw": 24.35244087054201,
          "cmd_pitch": 24.45977599999998
        },
        {
          "t": 1040,
          "expected_yaw": 28.790000000000003,
          "expected_pitch": 28.790000000000003,
          "real_yaw": 9.82555,
          "real_pitch": 9.02557,
          "cmd_yaw": 23.75244087054201,
          "cmd_pitch": 23.85977599999998
        },
        {
          "t": 1060,
          "expected_yaw": 29.19,
          "expected_pitch": 29.19,
          "real_yaw": 10.318,
          "real_pitch": 9.49457,
          "cmd_yaw": 23.15244087054201,
          "cmd_pitch": 23.595516000000043
        },
        {
          "t": 1080,
          "expected_yaw": 29.51,
          "expected_pitch": 29.51,
          "real_yaw": 10.81849,
          "real_pitch": 9.97563,
          "cmd_yaw": 22.93643099999997,
          "cmd_pitch": 23.78917599999998
        },
        {
          "t": 1100,
          "expected_yaw": 29.75,
          "expected_pitch": 29.75,
          "real_yaw": 11.323,
          "real_pitch": 10.467410000000001,
          "cmd_yaw": 23.08721100000001,
          "cmd_pitch": 23.954695999999988
        },
        {
          "t": 1120,
          "expected_yaw": 29.91,
          "expected_pitch": 29.91,
          "real_yaw": 11.82684,
          "real_pitch": 10.96723,
          "cmd_yaw": 23.25407100000001,
          "cmd_pitch": 24.10681600000002
        },
        {
          "t": 1140,
          "expected_yaw": 29.99,
          "expected_pitch": 29.99,
          "real_yaw": 12.32532,
          "real_pitch": 11.46973,
          "cmd_yaw": 23.450410999999953,
          "cmd_pitch": 24.25893599999996
        },
        {
          "t": 1160,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 12.81509,
          "real_pitch": 11.97156,
          "cmd_yaw": 23.685611000000023,
          "cmd_pitch": 24.43785600000002
        },
        {
          "t": 1180,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 13.2928,
          "real_pitch": 12.46937,
          "cmd_yaw": 23.95833099999998,
          "cmd_pitch": 24.638215999999968
        },
        {
          "t": 1200,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 13.759120000000001,
          "real_pitch": 12.96115,
          "cmd_yaw": 24.27527099999999,
          "cmd_pitch": 24.86671600000002
        },
        {
          "t": 1220,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 14.21606,
          "real_pitch": 13.44757,
          "cmd_yaw": 24.610970999999978,
          "cmd_pitch": 25.119335999999993
        },
        {
          "t": 1240,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 14.6663,
          "real_pitch": 13.92997,
          "cmd_yaw": 24.95337100000002,
          "cmd_pitch": 25.378656000000017
        },
        {
          "t": 1260,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 15.11453,
          "real_pitch": 14.41103,
          "cmd_yaw": 25.293090999999986,
          "cmd_pitch": 25.63797599999997
        },
        {
          "t": 1280,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 15.56343,
          "real_pitch": 14.8941,
          "cmd_yaw": 25.608691,
          "cmd_pitch": 25.88389600000001
        },
        {
          "t": 1300,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 16.01635,
          "real_pitch": 15.379850000000001,
          "cmd_yaw": 25.906871000000034,
          "cmd_pitch": 26.10569600000004
        },
        {
          "t": 1320,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 16.47597,
          "real_pitch": 15.87163,
          "cmd_yaw": 25.856911000000004,
          "cmd_pitch": 25.99811599999999
        },
        {
          "t": 1340,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 16.94229,
          "real_pitch": 16.36877,
          "cmd_yaw": 25.377471,
          "cmd_pitch": 25.45837600000002
        },
        {
          "t": 1360,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 17.41665,
          "real_pitch": 16.87261,
          "cmd_yaw": 24.777471,
          "cmd_pitch": 24.858376000000018
        },
        {
          "t": 1380,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 17.89838,
          "real_pitch": 17.38181,
          "cmd_yaw": 24.177470999999997,
          "cmd_pitch": 24.258376000000016
        },
        {
          "t": 1400,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 18.38681,
          "real_pitch": 17.89637,
          "cmd_yaw": 23.577470999999996,
          "cmd_pitch": 23.658376000000015
        },
        {
          "t": 1420,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 18.8806,
          "real_pitch": 18.41562,
          "cmd_yaw": 22.977470999999994,
          "cmd_pitch": 23.058376000000013
        },
        {
          "t": 1440,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 19.37774,
          "real_pitch": 18.936880000000002,
          "cmd_yaw": 22.377470999999993,
          "cmd_pitch": 22.458376000000012
        },
        {
          "t": 1460,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 19.87689,
          "real_pitch": 19.45948,
          "cmd_yaw": 21.77747099999999,
          "cmd_pitch": 21.85837600000001
        },
        {
          "t": 1480,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 20.37403,
          "real_pitch": 19.978730000000002,
          "cmd_yaw": 21.17747099999999,
          "cmd_pitch": 21.25837600000001
        },
        {
          "t": 1500,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 20.86648,
          "real_pitch": 20.492620000000002,
          "cmd_yaw": 20.57747099999999,
          "cmd_pitch": 20.658376000000008
        },
        {
          "t": 1520,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 21.35089,
          "real_pitch": 20.9978,
          "cmd_yaw": 19.977470999999987,
          "cmd_pitch": 20.058376000000006
        },
        {
          "t": 1540,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 21.82458,
          "real_pitch": 21.491590000000002,
          "cmd_yaw": 19.377470999999986,
          "cmd_pitch": 19.458376000000005
        },
        {
          "t": 1560,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 22.28621,
          "real_pitch": 21.97399,
          "cmd_yaw": 18.777470999999984,
          "cmd_pitch": 18.858376000000003
        },
        {
          "t": 1580,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 22.735110000000002,
          "real_pitch": 22.44366,
          "cmd_yaw": 18.177470999999983,
          "cmd_pitch": 18.258376000000002
        },
        {
          "t": 1600,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 23.171950000000002,
          "real_pitch": 22.90127,
          "cmd_yaw": 17.57747099999998,
          "cmd_pitch": 17.658376
        },
        {
          "t": 1620,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 23.59606,
          "real_pitch": 23.34615,
          "cmd_yaw": 16.97747099999998,
          "cmd_pitch": 17.058376
        },
        {
          "t": 1640,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 24.00878,
          "real_pitch": 23.77897,
          "cmd_yaw": 16.377470999999982,
          "cmd_pitch": 16.458375999999998
        },
        {
          "t": 1660,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 24.41011,
          "real_pitch": 24.200400000000002,
          "cmd_yaw": 15.777470999999982,
          "cmd_pitch": 15.858375999999994
        },
        {
          "t": 1680,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 24.800050000000002,
          "real_pitch": 24.61111,
          "cmd_yaw": 15.177470999999983,
          "cmd_pitch": 15.258375999999995
        },
        {
          "t": 1700,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 25.179270000000002,
          "real_pitch": 25.011100000000003,
          "cmd_yaw": 14.577470999999983,
          "cmd_pitch": 14.658375999999995
        },
        {
          "t": 1720,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 25.5471,
          "real_pitch": 25.39903,
          "cmd_yaw": 13.977470999999984,
          "cmd_pitch": 14.058375999999996
        },
        {
          "t": 1740,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 25.90354,
          "real_pitch": 25.77624,
          "cmd_yaw": 13.377470999999984,
          "cmd_pitch": 13.458375999999996
        },
        {
          "t": 1760,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 26.24792,
          "real_pitch": 26.14072,
          "cmd_yaw": 12.777470999999984,
          "cmd_pitch": 12.858375999999996
        },
        {
          "t": 1780,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 26.58091,
          "real_pitch": 26.49448,
          "cmd_yaw": 12.177470999999985,
          "cmd_pitch": 12.258375999999997
        },
        {
          "t": 1800,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 26.90184,
          "real_pitch": 26.83551,
          "cmd_yaw": 11.577470999999985,
          "cmd_pitch": 11.658375999999997
        },
        {
          "t": 1820,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 27.21004,
          "real_pitch": 27.16381,
          "cmd_yaw": 10.977470999999985,
          "cmd_pitch": 11.058375999999997
        },
        {
          "t": 1840,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 27.50685,
          "real_pitch": 27.48072,
          "cmd_yaw": 10.377470999999986,
          "cmd_pitch": 10.458375999999998
        },
        {
          "t": 1860,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 27.79093,
          "real_pitch": 27.7849,
          "cmd_yaw": 9.777470999999986,
          "cmd_pitch": 9.858375999999998
        },
        {
          "t": 1880,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 28.06295,
          "real_pitch": 28.07769,
          "cmd_yaw": 9.177470999999986,
          "cmd_pitch": 9.258375999999998
        },
        {
          "t": 1900,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 28.32291,
          "real_pitch": 28.35775,
          "cmd_yaw": 8.577470999999987,
          "cmd_pitch": 8.658375999999999
        },
        {
          "t": 1920,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 28.57148,
          "real_pitch": 28.62642,
          "cmd_yaw": 7.977470999999987,
          "cmd_pitch": 8.058375999999999
        },
        {
          "t": 1940,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 28.80732,
          "real_pitch": 28.88303,
          "cmd_yaw": 7.3774709999999875,
          "cmd_pitch": 7.4583759999999995
        },
        {
          "t": 1960,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.03177,
          "real_pitch": 29.127580000000002,
          "cmd_yaw": 6.777470999999988,
          "cmd_pitch": 6.858376
        },
        {
          "t": 1980,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.24416,
          "real_pitch": 29.36007,
          "cmd_yaw": 6.177470999999988,
          "cmd_pitch": 6.258376
        },
        {
          "t": 2000,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.444490000000002,
          "real_pitch": 29.58117,
          "cmd_yaw": 5.5774709999999885,
          "cmd_pitch": 5.6583760000000005
        },
        {
          "t": 2020,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.63276,
          "real_pitch": 29.790210000000002,
          "cmd_yaw": 4.977470999999989,
          "cmd_pitch": 5.058376000000001
        },
        {
          "t": 2040,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.80964,
          "real_pitch": 29.986520000000002,
          "cmd_yaw": 4.377470999999988,
          "cmd_pitch": 4.458376000000001
        },
        {
          "t": 2060,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.97379,
          "real_pitch": 30.17144,
          "cmd_yaw": 3.7774709999999883,
          "cmd_pitch": 3.8583760000000016
        },
        {
          "t": 2080,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.12655,
          "real_pitch": 30.3443,
          "cmd_yaw": 3.177470999999988,
          "cmd_pitch": 3.2583760000000015
        },
        {
          "t": 2100,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.26658,
          "real_pitch": 30.505100000000002,
          "cmd_yaw": 2.577470999999988,
          "cmd_pitch": 2.6583760000000014
        },
        {
          "t": 2120,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.395220000000002,
          "real_pitch": 30.65317,
          "cmd_yaw": 1.977470999999988,
          "cmd_pitch": 2.0583760000000013
        },
        {
          "t": 2140,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.51113,
          "real_pitch": 30.78985,
          "cmd_yaw": 1.3774709999999881,
          "cmd_pitch": 1.4583760000000012
        },
        {
          "t": 2160,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.615650000000002,
          "real_pitch": 30.91514,
          "cmd_yaw": 0.7774709999999881,
          "cmd_pitch": 0.8583760000000011
        },
        {
          "t": 2180,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.70811,
          "real_pitch": 31.0277,
          "cmd_yaw": 0.17747099999998817,
          "cmd_pitch": 0.2583760000000012
        },
        {
          "t": 2200,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.788510000000002,
          "real_pitch": 31.1282,
          "cmd_yaw": -0.4225290000000118,
          "cmd_pitch": -0.34162399999999876
        },
        {
          "t": 2220,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.85685,
          "real_pitch": 31.21664,
          "cmd_yaw": -1.022529000000012,
          "cmd_pitch": -0.9416239999999987
        },
        {
          "t": 2240,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.913130000000002,
          "real_pitch": 31.29369,
          "cmd_yaw": -1.496608999999998,
          "cmd_pitch": -1.5416239999999988
        },
        {
          "t": 2260,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.95735,
          "real_pitch": 31.35801,
          "cmd_yaw": -1.536809000000011,
          "cmd_pitch": -2.141623999999999
        },
        {
          "t": 2280,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.990180000000002,
          "real_pitch": 31.41094,
          "cmd_yaw": -1.552888999999999,
          "cmd_pitch": -2.741623999999999
        },
        {
          "t": 2300,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 31.01028,
          "real_pitch": 31.451810000000002,
          "cmd_yaw": -1.5502090000000082,
          "cmd_pitch": -3.341623999999999
        },
        {
          "t": 2320,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 31.018990000000002,
          "real_pitch": 31.480620000000002,
          "cmd_yaw": -1.5140289999999994,
          "cmd_pitch": -3.456524000000014
        },
        {
          "t": 2340,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 31.01564,
          "real_pitch": 31.49737,
          "cmd_yaw": -1.4631090000000087,
          "cmd_pitch": -3.4417840000000037
        },
        {
          "t": 2360,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 31.0009,
          "real_pitch": 31.50206,
          "cmd_yaw": -1.384048999999996,
          "cmd_pitch": -3.40292399999999
        },
        {
          "t": 2380,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.976110000000002,
          "real_pitch": 31.494690000000002,
          "cmd_yaw": -1.2862290000000045,
          "cmd_pitch": -3.339944000000001
        },
        {
          "t": 2400,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.94395,
          "real_pitch": 31.475260000000002,
          "cmd_yaw": -1.1763490000000076,
          "cmd_pitch": -3.2528440000000156
        },
        {
          "t": 2420,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.90576,
          "real_pitch": 31.44444,
          "cmd_yaw": -1.0678089999999956,
          "cmd_pitch": -3.1416240000000055
        },
        {
          "t": 2440,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.865560000000002,
          "real_pitch": 31.402900000000002,
          "cmd_yaw": -0.9552490000000006,
          "cmd_pitch": -3.011643999999988
        },
        {
          "t": 2460,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.82335,
          "real_pitch": 31.35332,
          "cmd_yaw": -0.8627890000000121,
          "cmd_pitch": -2.864244000000019
        },
        {
          "t": 2480,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.78248,
          "real_pitch": 31.297710000000002,
          "cmd_yaw": -0.7663089999999982,
          "cmd_pitch": -2.716843999999986
        },
        {
          "t": 2500,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.74228,
          "real_pitch": 31.23875,
          "cmd_yaw": -0.6926089999999888,
          "cmd_pitch": -2.5694440000000167
        },
        {
          "t": 2520,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.70476,
          "real_pitch": 31.17845,
          "cmd_yaw": -0.6162290000000098,
          "cmd_pitch": -2.431423999999984
        },
        {
          "t": 2540,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.668580000000002,
          "real_pitch": 31.119490000000003,
          "cmd_yaw": -0.5572689999999966,
          "cmd_pitch": -2.302784000000015
        },
        {
          "t": 2560,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.635080000000002,
          "real_pitch": 31.061870000000003,
          "cmd_yaw": -0.49294900000001574,
          "cmd_pitch": -2.192904000000011
        },
        {
          "t": 2580,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.60292,
          "real_pitch": 31.00693,
          "cmd_yaw": -0.44202900000000367,
          "cmd_pitch": -2.085704000000005
        },
        {
          "t": 2600,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.572100000000002,
          "real_pitch": 30.95534,
          "cmd_yaw": -0.38574899999999557,
          "cmd_pitch": -1.9919039999999892
        },
        {
          "t": 2620,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.54262,
          "real_pitch": 30.90643,
          "cmd_yaw": -0.3321490000000139,
          "cmd_pitch": -1.9088239999999939
        },
        {
          "t": 2640,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.514480000000002,
          "real_pitch": 30.85953,
          "cmd_yaw": -0.2812289999999805,
          "cmd_pitch": -1.8270840000000046
        },
        {
          "t": 2660,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.48768,
          "real_pitch": 30.81531,
          "cmd_yaw": -0.23298900000002332,
          "cmd_pitch": -1.745343999999994
        },
        {
          "t": 2680,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.462220000000002,
          "real_pitch": 30.773770000000003,
          "cmd_yaw": -0.18742899999999307,
          "cmd_pitch": -1.672984000000005
        },
        {
          "t": 2700,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.437430000000003,
          "real_pitch": 30.73357,
          "cmd_yaw": -0.14454900000001059,
          "cmd_pitch": -1.605984000000019
        },
        {
          "t": 2720,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.413980000000002,
          "real_pitch": 30.69471,
          "cmd_yaw": -0.09898900000000876,
          "cmd_pitch": -1.5336239999999872
        },
        {
          "t": 2740,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.39187,
          "real_pitch": 30.658530000000003,
          "cmd_yaw": -0.060129000000001986,
          "cmd_pitch": -1.4639440000000032
        },
        {
          "t": 2760,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.371100000000002,
          "real_pitch": 30.62369,
          "cmd_yaw": -0.023948999999993226,
          "cmd_pitch": -1.4076640000000165
        },
        {
          "t": 2780,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.351000000000003,
          "real_pitch": 30.59019,
          "cmd_yaw": 0.009550999999989096,
          "cmd_pitch": -1.346023999999984
        },
        {
          "t": 2800,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.332240000000002,
          "real_pitch": 30.5587,
          "cmd_yaw": 0.04573099999999075,
          "cmd_pitch": -1.287063999999999
        },
        {
          "t": 2820,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.31482,
          "real_pitch": 30.528550000000003,
          "cmd_yaw": 0.07521099999999736,
          "cmd_pitch": -1.2361440000000155
        },
        {
          "t": 2840,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.298070000000003,
          "real_pitch": 30.500410000000002,
          "cmd_yaw": 0.10201100000000596,
          "cmd_pitch": -1.1838840000000115
        },
        {
          "t": 2860,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.28199,
          "real_pitch": 30.47361,
          "cmd_yaw": 0.13149099999998415,
          "cmd_pitch": -1.1396640000000016
        },
        {
          "t": 2880,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.26725,
          "real_pitch": 30.448150000000002,
          "cmd_yaw": 0.15963100000001307,
          "cmd_pitch": -1.0941039999999926
        },
        {
          "t": 2900,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.25251,
          "real_pitch": 30.4247,
          "cmd_yaw": 0.1810709999999972,
          "cmd_pitch": -1.0512240000000102
        },
        {
          "t": 2920,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.23911,
          "real_pitch": 30.40192,
          "cmd_yaw": 0.2105509999999967,
          "cmd_pitch": -1.0163840000000004
        },
        {
          "t": 2940,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.226380000000002,
          "real_pitch": 30.380480000000002,
          "cmd_yaw": 0.22931100000000415,
          "cmd_pitch": -0.9748439999999956
        },
        {
          "t": 2960,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.21432,
          "real_pitch": 30.36038,
          "cmd_yaw": 0.2507509999999812,
          "cmd_pitch": -0.9400040000000143
        },
        {
          "t": 2980,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.202930000000002,
          "real_pitch": 30.34095,
          "cmd_yaw": 0.27085100000000895,
          "cmd_pitch": -0.9078439999999812
        },
        {
          "t": 3000,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.19221,
          "real_pitch": 30.322860000000002,
          "cmd_yaw": 0.28961099999998796,
          "cmd_pitch": -0.8730039999999999
        },
        {
          "t": 3020,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.18149,
          "real_pitch": 30.30544,
          "cmd_yaw": 0.3070310000000177,
          "cmd_pitch": -0.8448640000000207
        },
        {
          "t": 3040,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.17211,
          "real_pitch": 30.289360000000002,
          "cmd_yaw": 0.32847099999999474,
          "cmd_pitch": -0.8140439999999938
        },
        {
          "t": 3060,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.16273,
          "real_pitch": 30.27395,
          "cmd_yaw": 0.339191000000001,
          "cmd_pitch": -0.7899240000000116
        },
        {
          "t": 3080,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.154020000000003,
          "real_pitch": 30.25921,
          "cmd_yaw": 0.35795100000000135,
          "cmd_pitch": -0.7631239999999817
        },
        {
          "t": 3100,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.14598,
          "real_pitch": 30.24514,
          "cmd_yaw": 0.3713509999999772,
          "cmd_pitch": -0.7376640000000005
        },
        {
          "t": 3120,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.13794,
          "real_pitch": 30.23241,
          "cmd_yaw": 0.38341100000000383,
          "cmd_pitch": -0.7135439999999971
        },
        {
          "t": 3140,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.130570000000002,
          "real_pitch": 30.21968,
          "cmd_yaw": 0.39949100000000615,
          "cmd_pitch": -0.6961240000000171
        },
        {
          "t": 3160,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.12387,
          "real_pitch": 30.207620000000002,
          "cmd_yaw": 0.410210999999984,
          "cmd_pitch": -0.6706639999999933
        },
        {
          "t": 3180,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.11717,
          "real_pitch": 30.1969,
          "cmd_yaw": 0.4195910000000126,
          "cmd_pitch": -0.6505640000000152
        },
        {
          "t": 3200,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.111140000000002,
          "real_pitch": 30.18618,
          "cmd_yaw": 0.43299099999998847,
          "cmd_pitch": -0.6371639999999825
        },
        {
          "t": 3220,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.10511,
          "real_pitch": 30.17613,
          "cmd_yaw": 0.4410309999999896,
          "cmd_pitch": -0.6157240000000055
        },
        {
          "t": 3240,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.09908,
          "real_pitch": 30.16675,
          "cmd_yaw": 0.45309100000001623,
          "cmd_pitch": -0.5996440000000032
        },
        {
          "t": 3260,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.09439,
          "real_pitch": 30.15804,
          "cmd_yaw": 0.4651509999999931,
          "cmd_pitch": -0.5849039999999999
        },
        {
          "t": 3280,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.08903,
          "real_pitch": 30.149330000000003,
          "cmd_yaw": 0.4664909999999992,
          "cmd_pitch": -0.5715039999999956
        },
        {
          "t": 3300,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.08434,
          "real_pitch": 30.14129,
          "cmd_yaw": 0.4812309999999954,
          "cmd_pitch": -0.5540840000000227
        },
        {
          "t": 3320,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.07965,
          "real_pitch": 30.13392,
          "cmd_yaw": 0.48659099999999855,
          "cmd_pitch": -0.5420239999999961
        },
        {
          "t": 3340,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.07563,
          "real_pitch": 30.12655,
          "cmd_yaw": 0.4959709999999987,
          "cmd_pitch": -0.5313039999999898
        },
        {
          "t": 3360,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.07161,
          "real_pitch": 30.11985,
          "cmd_yaw": 0.49999100000000285,
          "cmd_pitch": -0.5165640000000149
        },
        {
          "t": 3380,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.067590000000003,
          "real_pitch": 30.11382,
          "cmd_yaw": 0.508031000000004,
          "cmd_pitch": -0.5071839999999863
        },
        {
          "t": 3400,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.06424,
          "real_pitch": 30.10779,
          "cmd_yaw": 0.5160709999999767,
          "cmd_pitch": -0.4991440000000064
        },
        {
          "t": 3420,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.06089,
          "real_pitch": 30.101760000000002,
          "cmd_yaw": 0.5187510000000032,
          "cmd_pitch": -0.48708400000000823
        },
        {
          "t": 3440,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.05754,
          "real_pitch": 30.096400000000003,
          "cmd_yaw": 0.5254510000000053,
          "cmd_pitch": -0.47502400000001005
        },
        {
          "t": 3460,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.054190000000002,
          "real_pitch": 30.09104,
          "cmd_yaw": 0.5321510000000075,
          "cmd_pitch": -0.4683240000000079
        },
        {
          "t": 3480,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.05151,
          "real_pitch": 30.08635,
          "cmd_yaw": 0.5388509999999812,
          "cmd_pitch": -0.4576039999999803
        },
        {
          "t": 3500,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.048830000000002,
          "real_pitch": 30.08166,
          "cmd_yaw": 0.5401910000000086,
          "cmd_pitch": -0.4522439999999985
        },
        {
          "t": 3520,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.04615,
          "real_pitch": 30.077640000000002,
          "cmd_yaw": 0.5455509999999834,
          "cmd_pitch": -0.4428639999999983
        },
        {
          "t": 3540,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.043470000000003,
          "real_pitch": 30.072950000000002,
          "cmd_yaw": 0.5509110000000078,
          "cmd_pitch": -0.4388440000000226
        },
        {
          "t": 3560,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.04146,
          "real_pitch": 30.0696,
          "cmd_yaw": 0.5562709999999825,
          "cmd_pitch": -0.4254440000000041
        },
        {
          "t": 3580,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.038780000000003,
          "real_pitch": 30.06558,
          "cmd_yaw": 0.556271000000011,
          "cmd_pitch": -0.426783999999996
        },
        {
          "t": 3600,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.03677,
          "real_pitch": 30.06223,
          "cmd_yaw": 0.5656509999999827,
          "cmd_pitch": -0.4147239999999978
        },
        {
          "t": 3620,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.034760000000002,
          "real_pitch": 30.058880000000002,
          "cmd_yaw": 0.5656510000000111,
          "cmd_pitch": -0.4120439999999927
        },
        {
          "t": 3640,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.03275,
          "real_pitch": 30.05553,
          "cmd_yaw": 0.5696709999999868,
          "cmd_pitch": -0.40534400000001897
        },
        {
          "t": 3660,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.03141,
          "real_pitch": 30.05285,
          "cmd_yaw": 0.5736910000000123,
          "cmd_pitch": -0.3986439999999955
        },
        {
          "t": 3680,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.029400000000003,
          "real_pitch": 30.05017,
          "cmd_yaw": 0.572350999999992,
          "cmd_pitch": -0.3973039999999894
        },
        {
          "t": 3700,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.02806,
          "real_pitch": 30.04749,
          "cmd_yaw": 0.580390999999986,
          "cmd_pitch": -0.39194400000001467
        },
        {
          "t": 3720,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.02672,
          "real_pitch": 30.044810000000002,
          "cmd_yaw": 0.5790510000000154,
          "cmd_pitch": -0.3865839999999902
        },
        {
          "t": 3740,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.025380000000002,
          "real_pitch": 30.04213,
          "cmd_yaw": 0.5817309999999921,
          "cmd_pitch": -0.3812240000000155
        },
        {
          "t": 3760,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.02404,
          "real_pitch": 30.04012,
          "cmd_yaw": 0.5844109999999901,
          "cmd_pitch": -0.37586399999999104
        },
        {
          "t": 3780,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.0227,
          "real_pitch": 30.03811,
          "cmd_yaw": 0.5870910000000166,
          "cmd_pitch": -0.37586400000001235
        },
        {
          "t": 3800,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.02136,
          "real_pitch": 30.0361,
          "cmd_yaw": 0.5897709999999933,
          "cmd_pitch": -0.3718439999999869
        },
        {
          "t": 3820,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.020020000000002,
          "real_pitch": 30.034090000000003,
          "cmd_yaw": 0.5924509999999913,
          "cmd_pitch": -0.3678240000000112
        },
        {
          "t": 3840,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.01935,
          "real_pitch": 30.03208,
          "cmd_yaw": 0.5951309999999893,
          "cmd_pitch": -0.36380400000001417
        },
        {
          "t": 3860,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.01801,
          "real_pitch": 30.030070000000002,
          "cmd_yaw": 0.5924510000000197,
          "cmd_pitch": -0.3597839999999887
        },
        {
          "t": 3880,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.01734,
          "real_pitch": 30.02873,
          "cmd_yaw": 0.5991509999999934,
          "cmd_pitch": -0.355764000000013
        },
        {
          "t": 3900,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.016000000000002,
          "real_pitch": 30.02739,
          "cmd_yaw": 0.5964709999999954,
          "cmd_pitch": -0.3571039999999836
        },
        {
          "t": 3920,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.015330000000002,
          "real_pitch": 30.02605,
          "cmd_yaw": 0.6031709999999905,
          "cmd_pitch": -0.3544240000000069
        },
        {
          "t": 3940,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.014660000000003,
          "real_pitch": 30.02404,
          "cmd_yaw": 0.6004909999999924,
          "cmd_pitch": -0.3517440000000089
        },
        {
          "t": 3960,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.01399,
          "real_pitch": 30.02337,
          "cmd_yaw": 0.6018309999999915,
          "cmd_pitch": -0.3437039999999864
        },
        {
          "t": 3980,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.01332,
          "real_pitch": 30.02203,
          "cmd_yaw": 0.6031710000000189,
          "cmd_pitch": -0.35040400000000277
        },
        {
          "t": 4000,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.01198,
          "real_pitch": 30.020690000000002,
          "cmd_yaw": 0.6045109999999966,
          "cmd_pitch": -0.3437040000000077
        },
        {
          "t": 4020,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.01131,
          "real_pitch": 30.01935,
          "cmd_yaw": 0.6112109999999916,
          "cmd_pitch": -0.3410240000000097
        },
        {
          "t": 4040,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.01131,
          "real_pitch": 30.01868,
          "cmd_yaw": 0.6085309999999936,
          "cmd_pitch": -0.33834399999998327
        },
        {
          "t": 4060,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.010640000000002,
          "real_pitch": 30.01734,
          "cmd_yaw": 0.6045109999999966,
          "cmd_pitch": -0.3410240000000026
        },
        {
          "t": 4080,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.009970000000003,
          "real_pitch": 30.01667,
          "cmd_yaw": 0.6098709999999926,
          "cmd_pitch": -0.33432400000000756
        },
        {
          "t": 4100,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.0093,
          "real_pitch": 30.016000000000002,
          "cmd_yaw": 0.6112109999999916,
          "cmd_pitch": -0.3370040000000056
        },
        {
          "t": 4120,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00863,
          "real_pitch": 30.014660000000003,
          "cmd_yaw": 0.612551000000019,
          "cmd_pitch": -0.33566400000000657
        },
        {
          "t": 4140,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00863,
          "real_pitch": 30.01399,
          "cmd_yaw": 0.6138909999999967,
          "cmd_pitch": -0.3289640000000115
        },
        {
          "t": 4160,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00796,
          "real_pitch": 30.01332,
          "cmd_yaw": 0.6098709999999997,
          "cmd_pitch": -0.3316439999999811
        },
        {
          "t": 4180,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00729,
          "real_pitch": 30.01265,
          "cmd_yaw": 0.6152309999999958,
          "cmd_pitch": -0.33030400000000343
        },
        {
          "t": 4200,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00729,
          "real_pitch": 30.01198,
          "cmd_yaw": 0.6165709999999948,
          "cmd_pitch": -0.3289640000000044
        },
        {
          "t": 4220,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00662,
          "real_pitch": 30.01131,
          "cmd_yaw": 0.6125509999999977,
          "cmd_pitch": -0.3276240000000054
        },
        {
          "t": 4240,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00662,
          "real_pitch": 30.010640000000002,
          "cmd_yaw": 0.6179109999999938,
          "cmd_pitch": -0.3262840000000064
        },
        {
          "t": 4260,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.005950000000002,
          "real_pitch": 30.009970000000003,
          "cmd_yaw": 0.6138909999999967,
          "cmd_pitch": -0.3249440000000074
        },
        {
          "t": 4280,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.005950000000002,
          "real_pitch": 30.0093,
          "cmd_yaw": 0.6192509999999928,
          "cmd_pitch": -0.3236040000000084
        },
        {
          "t": 4300,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.005280000000003,
          "real_pitch": 30.0093,
          "cmd_yaw": 0.6152309999999958,
          "cmd_pitch": -0.32226399999998095
        },
        {
          "t": 4320,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.005280000000003,
          "real_pitch": 30.00863,
          "cmd_yaw": 0.6205909999999918,
          "cmd_pitch": -0.3262839999999993
        },
        {
          "t": 4340,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00461,
          "real_pitch": 30.00796,
          "cmd_yaw": 0.6165709999999948,
          "cmd_pitch": -0.32092400000000326
        },
        {
          "t": 4360,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00461,
          "real_pitch": 30.00796,
          "cmd_yaw": 0.6219310000000192,
          "cmd_pitch": -0.31958400000000425
        },
        {
          "t": 4380,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00461,
          "real_pitch": 30.00729,
          "cmd_yaw": 0.6179110000000009,
          "cmd_pitch": -0.3236040000000013
        },
        {
          "t": 4400,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00394,
          "real_pitch": 30.00662,
          "cmd_yaw": 0.6179110000000009,
          "cmd_pitch": -0.31824400000000524
        },
        {
          "t": 4420,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00394,
          "real_pitch": 30.00662,
          "cmd_yaw": 0.6232709999999969,
          "cmd_pitch": -0.31690400000000624
        },
        {
          "t": 4440,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00394,
          "real_pitch": 30.005950000000002,
          "cmd_yaw": 0.6192509999999999,
          "cmd_pitch": -0.32092400000000326
        },
        {
          "t": 4460,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00327,
          "real_pitch": 30.005950000000002,
          "cmd_yaw": 0.6192509999999999,
          "cmd_pitch": -0.3155640000000072
        },
        {
          "t": 4480,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00327,
          "real_pitch": 30.005280000000003,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": -0.31958400000000425
        },
        {
          "t": 4500,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00327,
          "real_pitch": 30.005280000000003,
          "cmd_yaw": 0.6205909999999989,
          "cmd_pitch": -0.3142240000000082
        },
        {
          "t": 4520,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.0026,
          "real_pitch": 30.00461,
          "cmd_yaw": 0.6205909999999989,
          "cmd_pitch": -0.31824400000000524
        },
        {
          "t": 4540,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.0026,
          "real_pitch": 30.00461,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3128839999999808
        },
        {
          "t": 4560,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.0026,
          "real_pitch": 30.00461,
          "cmd_yaw": 0.6219309999999979,
          "cmd_pitch": -0.31690399999999913
        },
        {
          "t": 4580,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.0026,
          "real_pitch": 30.00394,
          "cmd_yaw": 0.6219309999999979,
          "cmd_pitch": -0.31690399999999913
        },
        {
          "t": 4600,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.0026,
          "real_pitch": 30.00394,
          "cmd_yaw": 0.6219309999999979,
          "cmd_pitch": -0.3115440000000031
        },
        {
          "t": 4620,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00193,
          "real_pitch": 30.00394,
          "cmd_yaw": 0.6219309999999979,
          "cmd_pitch": -0.3155640000000001
        },
        {
          "t": 4640,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00193,
          "real_pitch": 30.00327,
          "cmd_yaw": 0.6272909999999939,
          "cmd_pitch": -0.3155640000000001
        },
        {
          "t": 4660,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00193,
          "real_pitch": 30.00327,
          "cmd_yaw": 0.6232709999999969,
          "cmd_pitch": -0.3102040000000041
        },
        {
          "t": 4680,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00193,
          "real_pitch": 30.00327,
          "cmd_yaw": 0.6232709999999969,
          "cmd_pitch": -0.3142240000000011
        },
        {
          "t": 4700,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00193,
          "real_pitch": 30.00327,
          "cmd_yaw": 0.6232709999999969,
          "cmd_pitch": -0.3142240000000011
        },
        {
          "t": 4720,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.00193,
          "real_pitch": 30.0026,
          "cmd_yaw": 0.6232709999999969,
          "cmd_pitch": -0.3142240000000011
        },
        {
          "t": 4740,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.001260000000002,
          "real_pitch": 30.0026,
          "cmd_yaw": 0.6232709999999969,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 4760,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.001260000000002,
          "real_pitch": 30.0026,
          "cmd_yaw": 0.628630999999993,
          "cmd_pitch": -0.3128840000000021
        },
        {
          "t": 4780,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.001260000000002,
          "real_pitch": 30.0026,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": -0.3128840000000021
        },
        {
          "t": 4800,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.001260000000002,
          "real_pitch": 30.0026,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": -0.3128840000000021
        },
        {
          "t": 4820,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.001260000000002,
          "real_pitch": 30.00193,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": -0.3128840000000021
        },
        {
          "t": 4840,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.001260000000002,
          "real_pitch": 30.00193,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": -0.30752400000000607
        },
        {
          "t": 4860,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.001260000000002,
          "real_pitch": 30.00193,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": -0.3115440000000031
        },
        {
          "t": 4880,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.001260000000002,
          "real_pitch": 30.00193,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": -0.3115440000000031
        },
        {
          "t": 4900,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.001260000000002,
          "real_pitch": 30.00193,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": -0.3115440000000031
        },
        {
          "t": 4920,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.001260000000002,
          "real_pitch": 30.00193,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": -0.3115440000000031
        },
        {
          "t": 4940,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.001260000000002,
          "real_pitch": 30.001260000000002,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": -0.3115440000000031
        },
        {
          "t": 4960,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.001260000000002,
          "cmd_yaw": 0.6246109999999959,
          "cmd_pitch": -0.30618400000000706
        },
        {
          "t": 4980,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.001260000000002,
          "cmd_yaw": 0.629970999999992,
          "cmd_pitch": -0.3102040000000041
        },
        {
          "t": 5000,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.001260000000002,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3102040000000041
        },
        {
          "t": 5020,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.001260000000002,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3102040000000041
        },
        {
          "t": 5040,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.001260000000002,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3102040000000041
        },
        {
          "t": 5060,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.001260000000002,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3102040000000041
        },
        {
          "t": 5080,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.001260000000002,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3102040000000041
        },
        {
          "t": 5100,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.001260000000002,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3102040000000041
        },
        {
          "t": 5120,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.001260000000002,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3102040000000041
        },
        {
          "t": 5140,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.001260000000002,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3102040000000041
        },
        {
          "t": 5160,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3102040000000041
        },
        {
          "t": 5180,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.30484400000000805
        },
        {
          "t": 5200,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5220,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5240,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5260,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5280,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5300,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5320,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5340,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5360,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 30.000590000000003,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5380,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.6259509999999949,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5400,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.6313110000000194,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5420,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5440,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5460,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5480,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5500,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5520,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5540,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5560,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 30.000590000000003,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5580,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 29.99992,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.3088640000000051
        },
        {
          "t": 5600,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 29.99992,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.3035039999999806
        },
        {
          "t": 5620,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 29.99992,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.30752399999999896
        },
        {
          "t": 5640,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 29.99992,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.30752399999999896
        },
        {
          "t": 5660,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 29.99992,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.30752399999999896
        },
        {
          "t": 5680,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 29.99992,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.30752399999999896
        },
        {
          "t": 5700,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 29.99992,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.30752399999999896
        },
        {
          "t": 5720,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 29.99992,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.30752399999999896
        },
        {
          "t": 5740,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 29.99992,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.30752399999999896
        },
        {
          "t": 5760,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 29.99992,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.30752399999999896
        },
        {
          "t": 5780,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 29.99992,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.30752399999999896
        },
        {
          "t": 5800,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 29.99992,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.30752399999999896
        },
        {
          "t": 5820,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 29.99992,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.30752399999999896
        },
        {
          "t": 5840,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 29.99992,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.30752399999999896
        },
        {
          "t": 5860,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 29.99992,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.30752399999999896
        },
        {
          "t": 5880,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 29.99992,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.30752399999999896
        },
        {
          "t": 5900,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 29.99992,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.30752399999999896
        },
        {
          "t": 5920,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 29.99992,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.30752399999999896
        },
        {
          "t": 5940,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 29.99992,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.30752399999999896
        },
        {
          "t": 5960,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 29.99992,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.30752399999999896
        },
        {
          "t": 5980,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 29.99992,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.30752399999999896
        },
        {
          "t": 6000,
          "expected_yaw": 30,
          "expected_pitch": 30,
          "real_yaw": 29.99992,
          "real_pitch": 29.99992,
          "cmd_yaw": 0.627291000000001,
          "cmd_pitch": -0.30752399999999896
        }
      ]
    },
    {
      "id": "d50_diag_pred",
      "name": "50° диагональ · кандидат ff_lead_pred",
      "cfg": {
        "stepDeg": 50,
        "diagonal": true,
        "controlLaw": "ff_lead_pred",
        "leadMs": 300,
        "durationMs": 6000
      },
      "notes": "Кандидат закона управления (опция R25), НЕ утверждённое исправление.",
      "metrics": {
        "overshootX": 1.47476,
        "overshootZ": 0.83558,
        "finalErrX": -0.00076,
        "finalErrZ": -0.00009,
        "cmdFlip": 3,
        "TV": 137.261251,
        "maxDeviationFromLine": 0.741911,
        "deviationAtMs": 1560,
        "numberOfZSignChanges": 2,
        "settleMs": 3800,
        "T_phys": 1997.666667
      },
      "theory": {
        "T_min": 1997.666667,
        "T_move": 1816.666667,
        "deadTimeMs": 181,
        "regime": "trapezoid",
        "a_eff": 200,
        "platform": "rk3588_mali"
      },
      "samples": [
        {
          "t": 0,
          "expected_yaw": 0,
          "expected_pitch": 0,
          "real_yaw": -0.01273,
          "real_pitch": 0.006030000000000001,
          "cmd_yaw": 0.627131,
          "cmd_pitch": -0.307684
        },
        {
          "t": 20,
          "expected_yaw": 0.04,
          "expected_pitch": 0.04,
          "real_yaw": -0.02479,
          "real_pitch": 0.012060000000000001,
          "cmd_yaw": 0.728971,
          "cmd_pitch": -0.355924
        },
        {
          "t": 40,
          "expected_yaw": 0.16,
          "expected_pitch": 0.16,
          "real_yaw": -0.03752,
          "real_pitch": 0.01876,
          "cmd_yaw": 0.749071,
          "cmd_pitch": -0.3679839999999999
        },
        {
          "t": 60,
          "expected_yaw": 0.36,
          "expected_pitch": 0.36,
          "real_yaw": -0.05025,
          "real_pitch": 0.02479,
          "cmd_yaw": 0.778551,
          "cmd_pitch": -0.3854040000000001
        },
        {
          "t": 80,
          "expected_yaw": 0.64,
          "expected_pitch": 0.64,
          "real_yaw": -0.06298000000000001,
          "real_pitch": 0.03082,
          "cmd_yaw": 0.9524408705420002,
          "cmd_pitch": -0.39344399999999985
        },
        {
          "t": 100,
          "expected_yaw": 1,
          "expected_pitch": 1,
          "real_yaw": -0.07437,
          "real_pitch": 0.03685,
          "cmd_yaw": 1.552440870542,
          "cmd_pitch": -0.4055039999999998
        },
        {
          "t": 120,
          "expected_yaw": 1.44,
          "expected_pitch": 1.44,
          "real_yaw": -0.08509,
          "real_pitch": 0.04154,
          "cmd_yaw": 2.152440870542,
          "cmd_pitch": 0.026343141996082453
        },
        {
          "t": 140,
          "expected_yaw": 1.9600000000000004,
          "expected_pitch": 1.9600000000000004,
          "real_yaw": -0.09313,
          "real_pitch": 0.04556,
          "cmd_yaw": 2.7524408705420003,
          "cmd_pitch": 0.6263431419960823
        },
        {
          "t": 160,
          "expected_yaw": 2.5500000000000003,
          "expected_pitch": 2.5500000000000003,
          "real_yaw": -0.09849000000000001,
          "real_pitch": 0.048240000000000005,
          "cmd_yaw": 3.3524408705420004,
          "cmd_pitch": 1.2263431419960824
        },
        {
          "t": 180,
          "expected_yaw": 3.15,
          "expected_pitch": 3.15,
          "real_yaw": -0.1005,
          "real_pitch": 0.04958,
          "cmd_yaw": 3.9524408705420004,
          "cmd_pitch": 1.8263431419960825
        },
        {
          "t": 200,
          "expected_yaw": 3.7500000000000004,
          "expected_pitch": 3.7500000000000004,
          "real_yaw": -0.09916,
          "real_pitch": 0.04891,
          "cmd_yaw": 4.552440870542001,
          "cmd_pitch": 2.4263431419960826
        },
        {
          "t": 220,
          "expected_yaw": 4.35,
          "expected_pitch": 4.35,
          "real_yaw": -0.09313,
          "real_pitch": 0.048240000000000005,
          "cmd_yaw": 5.152440870542001,
          "cmd_pitch": 3.0263431419960827
        },
        {
          "t": 240,
          "expected_yaw": 4.949999999999999,
          "expected_pitch": 4.949999999999999,
          "real_yaw": -0.08174000000000001,
          "real_pitch": 0.048240000000000005,
          "cmd_yaw": 5.752440870542,
          "cmd_pitch": 3.6263431419960828
        },
        {
          "t": 260,
          "expected_yaw": 5.550000000000001,
          "expected_pitch": 5.550000000000001,
          "real_yaw": -0.06298000000000001,
          "real_pitch": 0.051590000000000004,
          "cmd_yaw": 6.352440870542,
          "cmd_pitch": 4.226343141996082
        },
        {
          "t": 280,
          "expected_yaw": 6.15,
          "expected_pitch": 6.15,
          "real_yaw": -0.03484,
          "real_pitch": 0.0603,
          "cmd_yaw": 6.9524408705419996,
          "cmd_pitch": 4.826343141996082
        },
        {
          "t": 300,
          "expected_yaw": 6.75,
          "expected_pitch": 6.75,
          "real_yaw": 0.00335,
          "real_pitch": 0.07705000000000001,
          "cmd_yaw": 7.552440870541999,
          "cmd_pitch": 5.426343141996082
        },
        {
          "t": 320,
          "expected_yaw": 7.3500000000000005,
          "expected_pitch": 7.3500000000000005,
          "real_yaw": 0.0536,
          "real_pitch": 0.10385,
          "cmd_yaw": 8.152440870541998,
          "cmd_pitch": 6.026343141996081
        },
        {
          "t": 340,
          "expected_yaw": 7.950000000000001,
          "expected_pitch": 7.950000000000001,
          "real_yaw": 0.11591,
          "real_pitch": 0.14271,
          "cmd_yaw": 8.752440870542,
          "cmd_pitch": 6.626343141996081
        },
        {
          "t": 360,
          "expected_yaw": 8.55,
          "expected_pitch": 8.55,
          "real_yaw": 0.19028,
          "real_pitch": 0.19363,
          "cmd_yaw": 9.352440870541999,
          "cmd_pitch": 7.226343141996081
        },
        {
          "t": 380,
          "expected_yaw": 9.15,
          "expected_pitch": 9.15,
          "real_yaw": 0.27738,
          "real_pitch": 0.25728,
          "cmd_yaw": 9.952440870541999,
          "cmd_pitch": 7.82634314199608
        },
        {
          "t": 400,
          "expected_yaw": 9.75,
          "expected_pitch": 9.75,
          "real_yaw": 0.37654,
          "real_pitch": 0.33366,
          "cmd_yaw": 10.552440870541998,
          "cmd_pitch": 8.42634314199608
        },
        {
          "t": 420,
          "expected_yaw": 10.350000000000001,
          "expected_pitch": 10.350000000000001,
          "real_yaw": 0.48776,
          "real_pitch": 0.42210000000000003,
          "cmd_yaw": 11.152440870541998,
          "cmd_pitch": 9.02634314199608
        },
        {
          "t": 440,
          "expected_yaw": 10.950000000000001,
          "expected_pitch": 10.950000000000001,
          "real_yaw": 0.61037,
          "real_pitch": 0.5226000000000001,
          "cmd_yaw": 11.752440870541998,
          "cmd_pitch": 9.62634314199608
        },
        {
          "t": 460,
          "expected_yaw": 11.55,
          "expected_pitch": 11.55,
          "real_yaw": 0.74437,
          "real_pitch": 0.63382,
          "cmd_yaw": 12.352440870541997,
          "cmd_pitch": 10.226343141996079
        },
        {
          "t": 480,
          "expected_yaw": 12.149999999999999,
          "expected_pitch": 12.149999999999999,
          "real_yaw": 0.89043,
          "real_pitch": 0.75643,
          "cmd_yaw": 12.952440870541997,
          "cmd_pitch": 10.826343141996079
        },
        {
          "t": 500,
          "expected_yaw": 12.75,
          "expected_pitch": 12.75,
          "real_yaw": 1.0478800000000001,
          "real_pitch": 0.89043,
          "cmd_yaw": 13.552440870541997,
          "cmd_pitch": 11.426343141996078
        },
        {
          "t": 520,
          "expected_yaw": 13.35,
          "expected_pitch": 13.35,
          "real_yaw": 1.21672,
          "real_pitch": 1.03582,
          "cmd_yaw": 14.152440870541996,
          "cmd_pitch": 12.026343141996078
        },
        {
          "t": 540,
          "expected_yaw": 13.950000000000001,
          "expected_pitch": 13.950000000000001,
          "real_yaw": 1.39762,
          "real_pitch": 1.1926,
          "cmd_yaw": 14.752440870541996,
          "cmd_pitch": 12.626343141996077
        },
        {
          "t": 560,
          "expected_yaw": 14.55,
          "expected_pitch": 14.55,
          "real_yaw": 1.59058,
          "real_pitch": 1.36144,
          "cmd_yaw": 15.352440870541995,
          "cmd_pitch": 13.226343141996077
        },
        {
          "t": 580,
          "expected_yaw": 15.149999999999999,
          "expected_pitch": 15.149999999999999,
          "real_yaw": 1.7956,
          "real_pitch": 1.54301,
          "cmd_yaw": 15.952440870541995,
          "cmd_pitch": 13.826343141996077
        },
        {
          "t": 600,
          "expected_yaw": 15.749999999999998,
          "expected_pitch": 15.749999999999998,
          "real_yaw": 2.01268,
          "real_pitch": 1.73597,
          "cmd_yaw": 16.552440870541993,
          "cmd_pitch": 14.426343141996076
        },
        {
          "t": 620,
          "expected_yaw": 16.35,
          "expected_pitch": 16.35,
          "real_yaw": 2.24182,
          "real_pitch": 1.94099,
          "cmd_yaw": 17.152440870541994,
          "cmd_pitch": 15.026343141996076
        },
        {
          "t": 640,
          "expected_yaw": 16.95,
          "expected_pitch": 16.95,
          "real_yaw": 2.4830200000000002,
          "real_pitch": 2.15874,
          "cmd_yaw": 17.752440870541996,
          "cmd_pitch": 15.626343141996076
        },
        {
          "t": 660,
          "expected_yaw": 17.55,
          "expected_pitch": 17.55,
          "real_yaw": 2.7362800000000003,
          "real_pitch": 2.38788,
          "cmd_yaw": 18.352440870541997,
          "cmd_pitch": 16.22634314199608
        },
        {
          "t": 680,
          "expected_yaw": 18.15,
          "expected_pitch": 18.15,
          "real_yaw": 3.0016000000000003,
          "real_pitch": 2.62975,
          "cmd_yaw": 18.952440870542,
          "cmd_pitch": 16.82634314199608
        },
        {
          "t": 700,
          "expected_yaw": 18.749999999999996,
          "expected_pitch": 18.749999999999996,
          "real_yaw": 3.2783100000000003,
          "real_pitch": 2.88301,
          "cmd_yaw": 19.552440870542,
          "cmd_pitch": 17.42634314199608
        },
        {
          "t": 720,
          "expected_yaw": 19.349999999999998,
          "expected_pitch": 19.349999999999998,
          "real_yaw": 3.56775,
          "real_pitch": 3.14833,
          "cmd_yaw": 20.152440870542,
          "cmd_pitch": 18.026343141996083
        },
        {
          "t": 740,
          "expected_yaw": 19.95,
          "expected_pitch": 19.95,
          "real_yaw": 3.86925,
          "real_pitch": 3.42571,
          "cmd_yaw": 20.752440870542003,
          "cmd_pitch": 18.626343141996085
        },
        {
          "t": 760,
          "expected_yaw": 20.55,
          "expected_pitch": 20.55,
          "real_yaw": 4.18214,
          "real_pitch": 3.71515,
          "cmd_yaw": 21.352440870542004,
          "cmd_pitch": 19.226343141996086
        },
        {
          "t": 780,
          "expected_yaw": 21.15,
          "expected_pitch": 21.15,
          "real_yaw": 4.50709,
          "real_pitch": 4.01665,
          "cmd_yaw": 21.952440870542006,
          "cmd_pitch": 19.826343141996087
        },
        {
          "t": 800,
          "expected_yaw": 21.75,
          "expected_pitch": 21.75,
          "real_yaw": 4.8441,
          "real_pitch": 4.32954,
          "cmd_yaw": 22.552440870542007,
          "cmd_pitch": 20.42634314199609
        },
        {
          "t": 820,
          "expected_yaw": 22.349999999999998,
          "expected_pitch": 22.349999999999998,
          "real_yaw": 5.19317,
          "real_pitch": 4.65516,
          "cmd_yaw": 23.15244087054201,
          "cmd_pitch": 21.02634314199609
        },
        {
          "t": 840,
          "expected_yaw": 22.95,
          "expected_pitch": 22.95,
          "real_yaw": 5.5543000000000005,
          "real_pitch": 4.99217,
          "cmd_yaw": 23.75244087054201,
          "cmd_pitch": 21.62634314199609
        },
        {
          "t": 860,
          "expected_yaw": 23.549999999999997,
          "expected_pitch": 23.549999999999997,
          "real_yaw": 5.927490000000001,
          "real_pitch": 5.34124,
          "cmd_yaw": 24.35244087054201,
          "cmd_pitch": 22.226343141996093
        },
        {
          "t": 880,
          "expected_yaw": 24.15,
          "expected_pitch": 24.15,
          "real_yaw": 6.31274,
          "real_pitch": 5.7030400000000006,
          "cmd_yaw": 24.952440870542013,
          "cmd_pitch": 22.826343141996094
        },
        {
          "t": 900,
          "expected_yaw": 24.75,
          "expected_pitch": 24.75,
          "real_yaw": 6.71005,
          "real_pitch": 6.07623,
          "cmd_yaw": 25.552440870542014,
          "cmd_pitch": 23.426343141996096
        },
        {
          "t": 920,
          "expected_yaw": 25.35,
          "expected_pitch": 25.35,
          "real_yaw": 7.11875,
          "real_pitch": 6.46148,
          "cmd_yaw": 26.152440870542016,
          "cmd_pitch": 24.026343141996097
        },
        {
          "t": 940,
          "expected_yaw": 25.95,
          "expected_pitch": 25.95,
          "real_yaw": 7.54018,
          "real_pitch": 6.85879,
          "cmd_yaw": 26.752440870542017,
          "cmd_pitch": 24.6263431419961
        },
        {
          "t": 960,
          "expected_yaw": 26.549999999999997,
          "expected_pitch": 26.549999999999997,
          "real_yaw": 7.973,
          "real_pitch": 7.26816,
          "cmd_yaw": 27.35244087054202,
          "cmd_pitch": 25.2263431419961
        },
        {
          "t": 980,
          "expected_yaw": 27.15,
          "expected_pitch": 27.15,
          "real_yaw": 8.41855,
          "real_pitch": 7.68959,
          "cmd_yaw": 27.95244087054202,
          "cmd_pitch": 25.8263431419961
        },
        {
          "t": 1000,
          "expected_yaw": 27.75,
          "expected_pitch": 27.75,
          "real_yaw": 8.875490000000001,
          "real_pitch": 8.12241,
          "cmd_yaw": 28.55244087054202,
          "cmd_pitch": 26.426343141996103
        },
        {
          "t": 1020,
          "expected_yaw": 28.35,
          "expected_pitch": 28.35,
          "real_yaw": 9.34449,
          "real_pitch": 8.567960000000001,
          "cmd_yaw": 29.152440870542023,
          "cmd_pitch": 27.026343141996104
        },
        {
          "t": 1040,
          "expected_yaw": 28.95,
          "expected_pitch": 28.95,
          "real_yaw": 9.82555,
          "real_pitch": 9.02557,
          "cmd_yaw": 29.752440870542024,
          "cmd_pitch": 27.626343141996106
        },
        {
          "t": 1060,
          "expected_yaw": 29.55,
          "expected_pitch": 29.55,
          "real_yaw": 10.318670000000001,
          "real_pitch": 9.49457,
          "cmd_yaw": 30.352440870542026,
          "cmd_pitch": 28.226343141996107
        },
        {
          "t": 1080,
          "expected_yaw": 30.150000000000002,
          "expected_pitch": 30.150000000000002,
          "real_yaw": 10.82385,
          "real_pitch": 9.97563,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 28.82634314199611
        },
        {
          "t": 1100,
          "expected_yaw": 30.750000000000004,
          "expected_pitch": 30.750000000000004,
          "real_yaw": 11.341090000000001,
          "real_pitch": 10.46942,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.42634314199611
        },
        {
          "t": 1120,
          "expected_yaw": 31.35,
          "expected_pitch": 31.35,
          "real_yaw": 11.87039,
          "real_pitch": 10.9746,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1140,
          "expected_yaw": 31.949999999999996,
          "expected_pitch": 31.949999999999996,
          "real_yaw": 12.41175,
          "real_pitch": 11.49184,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1160,
          "expected_yaw": 32.55,
          "expected_pitch": 32.55,
          "real_yaw": 12.964500000000001,
          "real_pitch": 12.02114,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1180,
          "expected_yaw": 33.150000000000006,
          "expected_pitch": 33.150000000000006,
          "real_yaw": 13.52931,
          "real_pitch": 12.5625,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1200,
          "expected_yaw": 33.75,
          "expected_pitch": 33.75,
          "real_yaw": 14.104840000000001,
          "real_pitch": 13.115920000000001,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1220,
          "expected_yaw": 34.35,
          "expected_pitch": 34.35,
          "real_yaw": 14.68975,
          "real_pitch": 13.68073,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1240,
          "expected_yaw": 34.95,
          "expected_pitch": 34.95,
          "real_yaw": 15.281360000000001,
          "real_pitch": 14.256260000000001,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1260,
          "expected_yaw": 35.550000000000004,
          "expected_pitch": 35.550000000000004,
          "real_yaw": 15.876990000000001,
          "real_pitch": 14.84117,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1280,
          "expected_yaw": 36.150000000000006,
          "expected_pitch": 36.150000000000006,
          "real_yaw": 16.4753,
          "real_pitch": 15.432780000000001,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1300,
          "expected_yaw": 36.75000000000001,
          "expected_pitch": 36.75000000000001,
          "real_yaw": 17.073610000000002,
          "real_pitch": 16.02841,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1320,
          "expected_yaw": 37.35,
          "expected_pitch": 37.35,
          "real_yaw": 17.67259,
          "real_pitch": 16.62672,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1340,
          "expected_yaw": 37.95,
          "expected_pitch": 37.95,
          "real_yaw": 18.27023,
          "real_pitch": 17.2257,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1360,
          "expected_yaw": 38.550000000000004,
          "expected_pitch": 38.550000000000004,
          "real_yaw": 18.86787,
          "real_pitch": 17.82401,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1380,
          "expected_yaw": 39.15,
          "expected_pitch": 39.15,
          "real_yaw": 19.464840000000002,
          "real_pitch": 18.42232,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1400,
          "expected_yaw": 39.75,
          "expected_pitch": 39.75,
          "real_yaw": 20.06248,
          "real_pitch": 19.01996,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1420,
          "expected_yaw": 40.35,
          "expected_pitch": 40.35,
          "real_yaw": 20.66012,
          "real_pitch": 19.61693,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1440,
          "expected_yaw": 40.95,
          "expected_pitch": 40.95,
          "real_yaw": 21.25843,
          "real_pitch": 20.213900000000002,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1460,
          "expected_yaw": 41.550000000000004,
          "expected_pitch": 41.550000000000004,
          "real_yaw": 21.85808,
          "real_pitch": 20.81221,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1480,
          "expected_yaw": 42.150000000000006,
          "expected_pitch": 42.150000000000006,
          "real_yaw": 22.45773,
          "real_pitch": 21.41052,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1500,
          "expected_yaw": 42.75,
          "expected_pitch": 42.75,
          "real_yaw": 23.05805,
          "real_pitch": 22.0095,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1520,
          "expected_yaw": 43.35,
          "expected_pitch": 43.35,
          "real_yaw": 23.65837,
          "real_pitch": 22.60915,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1540,
          "expected_yaw": 43.95,
          "expected_pitch": 43.95,
          "real_yaw": 24.25869,
          "real_pitch": 23.20947,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1560,
          "expected_yaw": 44.550000000000004,
          "expected_pitch": 44.550000000000004,
          "real_yaw": 24.85901,
          "real_pitch": 23.80979,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1580,
          "expected_yaw": 45.150000000000006,
          "expected_pitch": 45.150000000000006,
          "real_yaw": 25.458660000000002,
          "real_pitch": 24.41011,
          "cmd_yaw": 30.26719100000001,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1600,
          "expected_yaw": 45.75000000000001,
          "expected_pitch": 45.75000000000001,
          "real_yaw": 26.058980000000002,
          "real_pitch": 25.01043,
          "cmd_yaw": 29.66719100000001,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1620,
          "expected_yaw": 46.35000000000001,
          "expected_pitch": 46.35000000000001,
          "real_yaw": 26.658630000000002,
          "real_pitch": 25.61075,
          "cmd_yaw": 29.067191000000008,
          "cmd_pitch": 29.092316
        },
        {
          "t": 1640,
          "expected_yaw": 46.95,
          "expected_pitch": 46.95,
          "real_yaw": 27.25828,
          "real_pitch": 26.2104,
          "cmd_yaw": 28.467191000000007,
          "cmd_pitch": 28.492316
        },
        {
          "t": 1660,
          "expected_yaw": 47.55,
          "expected_pitch": 47.55,
          "real_yaw": 27.85793,
          "real_pitch": 26.81072,
          "cmd_yaw": 27.867191000000005,
          "cmd_pitch": 27.892315999999997
        },
        {
          "t": 1680,
          "expected_yaw": 48.13222222222222,
          "expected_pitch": 48.13222222222222,
          "real_yaw": 28.45758,
          "real_pitch": 27.41037,
          "cmd_yaw": 27.267191000000004,
          "cmd_pitch": 27.292315999999996
        },
        {
          "t": 1700,
          "expected_yaw": 48.638888888888886,
          "expected_pitch": 48.638888888888886,
          "real_yaw": 29.05589,
          "real_pitch": 28.01002,
          "cmd_yaw": 26.667191000000003,
          "cmd_pitch": 26.692315999999995
        },
        {
          "t": 1720,
          "expected_yaw": 49.065555555555555,
          "expected_pitch": 49.065555555555555,
          "real_yaw": 29.650850000000002,
          "real_pitch": 28.609,
          "cmd_yaw": 26.067191,
          "cmd_pitch": 26.092315999999993
        },
        {
          "t": 1740,
          "expected_yaw": 49.41222222222222,
          "expected_pitch": 49.41222222222222,
          "real_yaw": 30.241120000000002,
          "real_pitch": 29.20664,
          "cmd_yaw": 25.467191,
          "cmd_pitch": 25.49231599999999
        },
        {
          "t": 1760,
          "expected_yaw": 49.67888888888889,
          "expected_pitch": 49.67888888888889,
          "real_yaw": 30.82335,
          "real_pitch": 29.80026,
          "cmd_yaw": 24.867191,
          "cmd_pitch": 24.89231599999999
        },
        {
          "t": 1780,
          "expected_yaw": 49.86555555555556,
          "expected_pitch": 49.86555555555556,
          "real_yaw": 31.39553,
          "real_pitch": 30.38785,
          "cmd_yaw": 24.267190999999997,
          "cmd_pitch": 24.43007600000001
        },
        {
          "t": 1800,
          "expected_yaw": 49.97222222222222,
          "expected_pitch": 49.97222222222222,
          "real_yaw": 31.95699,
          "real_pitch": 30.966730000000002,
          "cmd_yaw": 23.667190999999995,
          "cmd_pitch": 24.491075999999975
        },
        {
          "t": 1820,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 32.505720000000004,
          "real_pitch": 31.53489,
          "cmd_yaw": 23.644391000000006,
          "cmd_pitch": 24.585576
        },
        {
          "t": 1840,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 33.04172,
          "real_pitch": 32.09099,
          "cmd_yaw": 23.82331099999999,
          "cmd_pitch": 24.71357600000002
        },
        {
          "t": 1860,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 33.56566,
          "real_pitch": 32.63503,
          "cmd_yaw": 24.027691000000054,
          "cmd_pitch": 24.87373600000004
        },
        {
          "t": 1880,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 34.07687,
          "real_pitch": 33.16634,
          "cmd_yaw": 24.25217099999994,
          "cmd_pitch": 25.05801599999995
        },
        {
          "t": 1900,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 34.57602,
          "real_pitch": 33.68559,
          "cmd_yaw": 24.506131000000018,
          "cmd_pitch": 25.271776000000028
        },
        {
          "t": 1920,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 35.06445,
          "real_pitch": 34.196130000000004,
          "cmd_yaw": 24.78019100000001,
          "cmd_pitch": 25.50563600000002
        },
        {
          "t": 1940,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 35.54417,
          "real_pitch": 34.6993,
          "cmd_yaw": 25.067651000000005,
          "cmd_pitch": 25.736815999999973
        },
        {
          "t": 1960,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 36.01585,
          "real_pitch": 35.19912,
          "cmd_yaw": 25.360470999999954,
          "cmd_pitch": 25.974695999999977
        },
        {
          "t": 1980,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 36.48418,
          "real_pitch": 35.69827,
          "cmd_yaw": 25.523128777777764,
          "cmd_pitch": 26.052933777777763
        },
        {
          "t": 2000,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 36.951840000000004,
          "real_pitch": 36.19943,
          "cmd_yaw": 25.166568777777762,
          "cmd_pitch": 25.618653777777777
        },
        {
          "t": 2020,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 37.42084,
          "real_pitch": 36.70327,
          "cmd_yaw": 24.608602111111104,
          "cmd_pitch": 25.018653777777775
        },
        {
          "t": 2040,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 37.893860000000004,
          "real_pitch": 37.21247,
          "cmd_yaw": 24.008602111111102,
          "cmd_pitch": 24.418653777777774
        },
        {
          "t": 2060,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 38.37224,
          "real_pitch": 37.72569,
          "cmd_yaw": 23.4086021111111,
          "cmd_pitch": 23.818653777777772
        },
        {
          "t": 2080,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 38.85598,
          "real_pitch": 38.24427,
          "cmd_yaw": 22.8086021111111,
          "cmd_pitch": 23.21865377777777
        },
        {
          "t": 2100,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 39.34508,
          "real_pitch": 38.76553,
          "cmd_yaw": 22.208602111111098,
          "cmd_pitch": 22.61865377777777
        },
        {
          "t": 2120,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 39.83753,
          "real_pitch": 39.2888,
          "cmd_yaw": 21.608602111111097,
          "cmd_pitch": 22.018653777777768
        },
        {
          "t": 2140,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 40.32998,
          "real_pitch": 39.81006,
          "cmd_yaw": 21.008602111111095,
          "cmd_pitch": 21.418653777777767
        },
        {
          "t": 2160,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 40.81908,
          "real_pitch": 40.32663,
          "cmd_yaw": 20.408602111111094,
          "cmd_pitch": 20.818653777777765
        },
        {
          "t": 2180,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 41.30081,
          "real_pitch": 40.83516,
          "cmd_yaw": 19.808602111111092,
          "cmd_pitch": 20.218653777777764
        },
        {
          "t": 2200,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 41.772490000000005,
          "real_pitch": 41.33364,
          "cmd_yaw": 19.20860211111109,
          "cmd_pitch": 19.618653777777762
        },
        {
          "t": 2220,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 42.23211,
          "real_pitch": 41.81939,
          "cmd_yaw": 18.60860211111109,
          "cmd_pitch": 19.01865377777776
        },
        {
          "t": 2240,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 42.679,
          "real_pitch": 42.29308,
          "cmd_yaw": 18.008602111111088,
          "cmd_pitch": 18.41865377777776
        },
        {
          "t": 2260,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 43.11249,
          "real_pitch": 42.753370000000004,
          "cmd_yaw": 17.408602111111087,
          "cmd_pitch": 17.818653777777758
        },
        {
          "t": 2280,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 43.53325,
          "real_pitch": 43.2016,
          "cmd_yaw": 16.808602111111085,
          "cmd_pitch": 17.218653777777757
        },
        {
          "t": 2300,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 43.94195,
          "real_pitch": 43.63777,
          "cmd_yaw": 16.208602111111087,
          "cmd_pitch": 16.618653777777755
        },
        {
          "t": 2320,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 44.33926,
          "real_pitch": 44.06188,
          "cmd_yaw": 15.608602111111088,
          "cmd_pitch": 16.018653777777754
        },
        {
          "t": 2340,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 44.72518,
          "real_pitch": 44.47527,
          "cmd_yaw": 15.008602111111088,
          "cmd_pitch": 15.418653777777752
        },
        {
          "t": 2360,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 45.10038,
          "real_pitch": 44.87794,
          "cmd_yaw": 14.408602111111088,
          "cmd_pitch": 14.818653777777753
        },
        {
          "t": 2380,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 45.46486,
          "real_pitch": 45.269220000000004,
          "cmd_yaw": 13.808602111111089,
          "cmd_pitch": 14.218653777777753
        },
        {
          "t": 2400,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 45.817280000000004,
          "real_pitch": 45.64911,
          "cmd_yaw": 13.20860211111109,
          "cmd_pitch": 13.618653777777753
        },
        {
          "t": 2420,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 46.15898,
          "real_pitch": 46.017610000000005,
          "cmd_yaw": 12.60860211111109,
          "cmd_pitch": 13.018653777777754
        },
        {
          "t": 2440,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 46.488620000000004,
          "real_pitch": 46.374050000000004,
          "cmd_yaw": 12.00860211111109,
          "cmd_pitch": 12.418653777777754
        },
        {
          "t": 2460,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 46.806200000000004,
          "real_pitch": 46.718430000000005,
          "cmd_yaw": 11.40860211111109,
          "cmd_pitch": 11.818653777777754
        },
        {
          "t": 2480,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 47.11172,
          "real_pitch": 47.05075,
          "cmd_yaw": 10.80860211111109,
          "cmd_pitch": 11.218653777777755
        },
        {
          "t": 2500,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 47.40451,
          "real_pitch": 47.37034,
          "cmd_yaw": 10.208602111111091,
          "cmd_pitch": 10.618653777777755
        },
        {
          "t": 2520,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 47.68524,
          "real_pitch": 47.67787,
          "cmd_yaw": 9.608602111111091,
          "cmd_pitch": 10.018653777777756
        },
        {
          "t": 2540,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 47.95391,
          "real_pitch": 47.97401,
          "cmd_yaw": 9.008602111111092,
          "cmd_pitch": 9.418653777777756
        },
        {
          "t": 2560,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 48.21052,
          "real_pitch": 48.25742,
          "cmd_yaw": 8.408602111111092,
          "cmd_pitch": 8.818653777777756
        },
        {
          "t": 2580,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 48.45574,
          "real_pitch": 48.52877,
          "cmd_yaw": 7.808602111111092,
          "cmd_pitch": 8.218653777777757
        },
        {
          "t": 2600,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 48.688230000000004,
          "real_pitch": 48.78873,
          "cmd_yaw": 7.208602111111093,
          "cmd_pitch": 7.618653777777757
        },
        {
          "t": 2620,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 48.909330000000004,
          "real_pitch": 49.03663,
          "cmd_yaw": 6.608602111111093,
          "cmd_pitch": 7.018653777777757
        },
        {
          "t": 2640,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 49.11837,
          "real_pitch": 49.27247,
          "cmd_yaw": 6.008602111111093,
          "cmd_pitch": 6.418653777777758
        },
        {
          "t": 2660,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 49.31535,
          "real_pitch": 49.49625,
          "cmd_yaw": 5.408602111111094,
          "cmd_pitch": 5.818653777777758
        },
        {
          "t": 2680,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 49.50027,
          "real_pitch": 49.70864,
          "cmd_yaw": 4.808602111111094,
          "cmd_pitch": 5.218653777777758
        },
        {
          "t": 2700,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 49.6738,
          "real_pitch": 49.908300000000004,
          "cmd_yaw": 4.208602111111094,
          "cmd_pitch": 4.618653777777759
        },
        {
          "t": 2720,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 49.8346,
          "real_pitch": 50.09657,
          "cmd_yaw": 3.6086021111110935,
          "cmd_pitch": 4.018653777777759
        },
        {
          "t": 2740,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 49.98334,
          "real_pitch": 50.272110000000005,
          "cmd_yaw": 3.0086021111110934,
          "cmd_pitch": 3.418653777777759
        },
        {
          "t": 2760,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.12069,
          "real_pitch": 50.436260000000004,
          "cmd_yaw": 2.4086021111110933,
          "cmd_pitch": 2.818653777777759
        },
        {
          "t": 2780,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.24531,
          "real_pitch": 50.58768,
          "cmd_yaw": 1.8086021111110933,
          "cmd_pitch": 2.218653777777759
        },
        {
          "t": 2800,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.358540000000005,
          "real_pitch": 50.72771,
          "cmd_yaw": 1.2086021111110934,
          "cmd_pitch": 1.6186537777777588
        },
        {
          "t": 2820,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.45971,
          "real_pitch": 50.85568,
          "cmd_yaw": 0.6086021111110934,
          "cmd_pitch": 1.0186537777777587
        },
        {
          "t": 2840,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.54882,
          "real_pitch": 50.97159,
          "cmd_yaw": 0.008602111111093436,
          "cmd_pitch": 0.41865377777775875
        },
        {
          "t": 2860,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.6252,
          "real_pitch": 51.07544,
          "cmd_yaw": -0.5913978888889065,
          "cmd_pitch": -0.18134622222224123
        },
        {
          "t": 2880,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.69019,
          "real_pitch": 51.16723,
          "cmd_yaw": -1.0815490000000012,
          "cmd_pitch": -0.7813462222222411
        },
        {
          "t": 2900,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.743790000000004,
          "real_pitch": 51.24763,
          "cmd_yaw": -1.1431890000000124,
          "cmd_pitch": -1.3813462222222412
        },
        {
          "t": 2920,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.78466,
          "real_pitch": 51.3153,
          "cmd_yaw": -1.1820490000000263,
          "cmd_pitch": -1.9813462222222413
        },
        {
          "t": 2940,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.81347,
          "real_pitch": 51.37091,
          "cmd_yaw": -1.187408999999994,
          "cmd_pitch": -2.5813462222222414
        },
        {
          "t": 2960,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.830890000000004,
          "real_pitch": 51.415130000000005,
          "cmd_yaw": -1.1726690000000048,
          "cmd_pitch": -3.1813462222222415
        },
        {
          "t": 2980,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.83558,
          "real_pitch": 51.44729,
          "cmd_yaw": -1.1391690000000154,
          "cmd_pitch": -3.4032640000000267
        },
        {
          "t": 3000,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.829550000000005,
          "real_pitch": 51.46672,
          "cmd_yaw": -1.0721689999999797,
          "cmd_pitch": -3.39522399999999
        },
        {
          "t": 3020,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.81347,
          "real_pitch": 51.47476,
          "cmd_yaw": -0.9957890000000361,
          "cmd_pitch": -3.3577040000000036
        },
        {
          "t": 3040,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.78935,
          "real_pitch": 51.47074,
          "cmd_yaw": -0.9033289999999908,
          "cmd_pitch": -3.305444000000014
        },
        {
          "t": 3060,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.75987,
          "real_pitch": 51.454660000000004,
          "cmd_yaw": -0.806848999999977,
          "cmd_pitch": -3.225043999999974
        },
        {
          "t": 3080,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.72637,
          "real_pitch": 51.426520000000004,
          "cmd_yaw": -0.7157290000000017,
          "cmd_pitch": -3.120524000000037
        },
        {
          "t": 3100,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.6922,
          "real_pitch": 51.38833,
          "cmd_yaw": -0.6246090000000265,
          "cmd_pitch": -2.991884000000004
        },
        {
          "t": 3120,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.658030000000004,
          "real_pitch": 51.34143,
          "cmd_yaw": -0.5522489999999806,
          "cmd_pitch": -2.855204000000006
        },
        {
          "t": 3140,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.62453,
          "real_pitch": 51.28783,
          "cmd_yaw": -0.4839090000000311,
          "cmd_pitch": -2.709144
        },
        {
          "t": 3160,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.59304,
          "real_pitch": 51.23021,
          "cmd_yaw": -0.42092899999997824,
          "cmd_pitch": -2.5617439999999814
        },
        {
          "t": 3180,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.56289,
          "real_pitch": 51.17125,
          "cmd_yaw": -0.3700090000000159,
          "cmd_pitch": -2.422383999999999
        },
        {
          "t": 3200,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.53475,
          "real_pitch": 51.11229,
          "cmd_yaw": -0.31774900000001194,
          "cmd_pitch": -2.296424000000007
        },
        {
          "t": 3220,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.50795,
          "real_pitch": 51.05534,
          "cmd_yaw": -0.273529000000002,
          "cmd_pitch": -2.178504000000009
        },
        {
          "t": 3240,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.48182,
          "real_pitch": 51.00107,
          "cmd_yaw": -0.2279689999999931,
          "cmd_pitch": -2.076663999999999
        },
        {
          "t": 3260,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.4577,
          "real_pitch": 50.94948,
          "cmd_yaw": -0.17972899999998615,
          "cmd_pitch": -1.9842039999999823
        },
        {
          "t": 3280,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.43425,
          "real_pitch": 50.90124,
          "cmd_yaw": -0.14354900000002713,
          "cmd_pitch": -1.8971040000000183
        },
        {
          "t": 3300,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.41147,
          "real_pitch": 50.85501,
          "cmd_yaw": -0.10066899999997359,
          "cmd_pitch": -1.8207240000000038
        },
        {
          "t": 3320,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.39003,
          "real_pitch": 50.810790000000004,
          "cmd_yaw": -0.05912900000001853,
          "cmd_pitch": -1.7403239999999922
        },
        {
          "t": 3340,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.369260000000004,
          "real_pitch": 50.76925,
          "cmd_yaw": -0.02428900000001588,
          "cmd_pitch": -1.6639440000000345
        },
        {
          "t": 3360,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.349160000000005,
          "real_pitch": 50.72905,
          "cmd_yaw": 0.013230999999984783,
          "cmd_pitch": -1.5969439999999704
        },
        {
          "t": 3380,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.330400000000004,
          "real_pitch": 50.69086,
          "cmd_yaw": 0.04941099999998644,
          "cmd_pitch": -1.5245840000000097
        },
        {
          "t": 3400,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.31298,
          "real_pitch": 50.65468,
          "cmd_yaw": 0.07889099999999305,
          "cmd_pitch": -1.4602640000000005
        },
        {
          "t": 3420,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.29623,
          "real_pitch": 50.61984,
          "cmd_yaw": 0.10569100000000164,
          "cmd_pitch": -1.3999639999999882
        },
        {
          "t": 3440,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.28015,
          "real_pitch": 50.58701,
          "cmd_yaw": 0.13517100000000826,
          "cmd_pitch": -1.3383240000000338
        },
        {
          "t": 3460,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.26541,
          "real_pitch": 50.55552,
          "cmd_yaw": 0.16331100000001586,
          "cmd_pitch": -1.284723999999974
        },
        {
          "t": 3480,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.25134,
          "real_pitch": 50.52604,
          "cmd_yaw": 0.18475099999997158,
          "cmd_pitch": -1.2297840000000146
        },
        {
          "t": 3500,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.23794,
          "real_pitch": 50.4979,
          "cmd_yaw": 0.2088710000000248,
          "cmd_pitch": -1.1828840000000067
        },
        {
          "t": 3520,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.225210000000004,
          "real_pitch": 50.4711,
          "cmd_yaw": 0.2316509999999795,
          "cmd_pitch": -1.1346439999999998
        },
        {
          "t": 3540,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.21315,
          "real_pitch": 50.446310000000004,
          "cmd_yaw": 0.25309099999997786,
          "cmd_pitch": -1.0890839999999908
        },
        {
          "t": 3560,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.20176,
          "real_pitch": 50.42219,
          "cmd_yaw": 0.27319100000003405,
          "cmd_pitch": -1.0515640000000328
        },
        {
          "t": 3580,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.19104,
          "real_pitch": 50.40008,
          "cmd_yaw": 0.29195099999999174,
          "cmd_pitch": -1.0073439999999803
        },
        {
          "t": 3600,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.18099,
          "real_pitch": 50.378640000000004,
          "cmd_yaw": 0.30937099999999307,
          "cmd_pitch": -0.9751840000000183
        },
        {
          "t": 3620,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.17094,
          "real_pitch": 50.358540000000005,
          "cmd_yaw": 0.3254509999999954,
          "cmd_pitch": -0.9363240000000186
        },
        {
          "t": 3640,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.16223,
          "real_pitch": 50.339110000000005,
          "cmd_yaw": 0.3455509999999947,
          "cmd_pitch": -0.904164000000014
        },
        {
          "t": 3660,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.15352,
          "real_pitch": 50.321020000000004,
          "cmd_yaw": 0.354931000000002,
          "cmd_pitch": -0.8693240000000113
        },
        {
          "t": 3680,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.14548,
          "real_pitch": 50.3036,
          "cmd_yaw": 0.3723510000000033,
          "cmd_pitch": -0.8411840000000037
        },
        {
          "t": 3700,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.137440000000005,
          "real_pitch": 50.28752,
          "cmd_yaw": 0.3844110000000086,
          "cmd_pitch": -0.8103639999999981
        },
        {
          "t": 3720,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.13007,
          "real_pitch": 50.272110000000005,
          "cmd_yaw": 0.4004909999999541,
          "cmd_pitch": -0.7862439999999875
        },
        {
          "t": 3740,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.12337,
          "real_pitch": 50.25804,
          "cmd_yaw": 0.411211000000003,
          "cmd_pitch": -0.7594440000000358
        },
        {
          "t": 3760,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.11667,
          "real_pitch": 50.243970000000004,
          "cmd_yaw": 0.42059100000001026,
          "cmd_pitch": -0.7393439999999796
        },
        {
          "t": 3780,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.110640000000004,
          "real_pitch": 50.23057,
          "cmd_yaw": 0.43399100000001456,
          "cmd_pitch": -0.7112040000000288
        },
        {
          "t": 3800,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.10461,
          "real_pitch": 50.21851,
          "cmd_yaw": 0.442030999999966,
          "cmd_pitch": -0.6884239999999746
        },
        {
          "t": 3820,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.09858,
          "real_pitch": 50.20712,
          "cmd_yaw": 0.4540910000000139,
          "cmd_pitch": -0.6723440000000149
        },
        {
          "t": 3840,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.09389,
          "real_pitch": 50.195730000000005,
          "cmd_yaw": 0.4661510000000192,
          "cmd_pitch": -0.6535840000000146
        },
        {
          "t": 3860,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.08853,
          "real_pitch": 50.185680000000005,
          "cmd_yaw": 0.46749099999997556,
          "cmd_pitch": -0.6308040000000172
        },
        {
          "t": 3880,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.08384,
          "real_pitch": 50.17563,
          "cmd_yaw": 0.4822310000000215,
          "cmd_pitch": -0.618744000000012
        },
        {
          "t": 3900,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.07915,
          "real_pitch": 50.166250000000005,
          "cmd_yaw": 0.4875909999999749,
          "cmd_pitch": -0.5986439999999558
        },
        {
          "t": 3920,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.07513,
          "real_pitch": 50.157540000000004,
          "cmd_yaw": 0.4969710000000248,
          "cmd_pitch": -0.5839040000000519
        },
        {
          "t": 3940,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.071110000000004,
          "real_pitch": 50.148830000000004,
          "cmd_yaw": 0.5009909999999792,
          "cmd_pitch": -0.570504000000005
        },
        {
          "t": 3960,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.06709,
          "real_pitch": 50.14079,
          "cmd_yaw": 0.5090309999999733,
          "cmd_pitch": -0.5530840000000037
        },
        {
          "t": 3980,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.06374,
          "real_pitch": 50.13342,
          "cmd_yaw": 0.5170710000000242,
          "cmd_pitch": -0.5410239999999984
        },
        {
          "t": 4000,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.06039,
          "real_pitch": 50.12605,
          "cmd_yaw": 0.5197509999999795,
          "cmd_pitch": -0.5303039999999921
        },
        {
          "t": 4020,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.05704,
          "real_pitch": 50.119350000000004,
          "cmd_yaw": 0.5264510000000314,
          "cmd_pitch": -0.5155639999999888
        },
        {
          "t": 4040,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.05369,
          "real_pitch": 50.11332,
          "cmd_yaw": 0.5331509999999838,
          "cmd_pitch": -0.5061840000000384
        },
        {
          "t": 4060,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.051010000000005,
          "real_pitch": 50.10729,
          "cmd_yaw": 0.5398509999999789,
          "cmd_pitch": -0.49814399999998743
        },
        {
          "t": 4080,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.04833,
          "real_pitch": 50.10126,
          "cmd_yaw": 0.5411909999999779,
          "cmd_pitch": -0.48608399999998214
        },
        {
          "t": 4100,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.04565,
          "real_pitch": 50.0959,
          "cmd_yaw": 0.5465510000000308,
          "cmd_pitch": -0.4740240000000337
        },
        {
          "t": 4120,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.04364,
          "real_pitch": 50.090540000000004,
          "cmd_yaw": 0.5519109999999842,
          "cmd_pitch": -0.4673239999999818
        },
        {
          "t": 4140,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.04096,
          "real_pitch": 50.08585,
          "cmd_yaw": 0.5519109999999842,
          "cmd_pitch": -0.4566040000000324
        },
        {
          "t": 4160,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.03895,
          "real_pitch": 50.081160000000004,
          "cmd_yaw": 0.5612910000000341,
          "cmd_pitch": -0.4512439999999795
        },
        {
          "t": 4180,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.03694,
          "real_pitch": 50.07714,
          "cmd_yaw": 0.5612909999999914,
          "cmd_pitch": -0.44186400000002907
        },
        {
          "t": 4200,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.03493,
          "real_pitch": 50.07312,
          "cmd_yaw": 0.5653109999999885,
          "cmd_pitch": -0.4378439999999752
        },
        {
          "t": 4220,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.032920000000004,
          "real_pitch": 50.0691,
          "cmd_yaw": 0.5693309999999855,
          "cmd_pitch": -0.4298040000000238
        },
        {
          "t": 4240,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.03091,
          "real_pitch": 50.06508,
          "cmd_yaw": 0.5733509999999825,
          "cmd_pitch": -0.4217639999999729
        },
        {
          "t": 4260,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.02957,
          "real_pitch": 50.061730000000004,
          "cmd_yaw": 0.5773710000000364,
          "cmd_pitch": -0.41372400000002146
        },
        {
          "t": 4280,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.02823,
          "real_pitch": 50.05838,
          "cmd_yaw": 0.5760309999999947,
          "cmd_pitch": -0.41104400000002345
        },
        {
          "t": 4300,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.02622,
          "real_pitch": 50.05503,
          "cmd_yaw": 0.5787109999999928,
          "cmd_pitch": -0.40434399999997156
        },
        {
          "t": 4320,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.02488,
          "real_pitch": 50.052350000000004,
          "cmd_yaw": 0.5867509999999868,
          "cmd_pitch": -0.39764400000001915
        },
        {
          "t": 4340,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.023540000000004,
          "real_pitch": 50.04967,
          "cmd_yaw": 0.5854109999999878,
          "cmd_pitch": -0.39630400000002014
        },
        {
          "t": 4360,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.022200000000005,
          "real_pitch": 50.04699,
          "cmd_yaw": 0.5880909999999858,
          "cmd_pitch": -0.39094399999996726
        },
        {
          "t": 4380,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.02153,
          "real_pitch": 50.04431,
          "cmd_yaw": 0.5907709999999838,
          "cmd_pitch": -0.38558400000001386
        },
        {
          "t": 4400,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.02019,
          "real_pitch": 50.042300000000004,
          "cmd_yaw": 0.5880910000000427,
          "cmd_pitch": -0.3802240000000178
        },
        {
          "t": 4420,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.01885,
          "real_pitch": 50.03962,
          "cmd_yaw": 0.5947909999999951,
          "cmd_pitch": -0.3802240000000178
        },
        {
          "t": 4440,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.01818,
          "real_pitch": 50.03761,
          "cmd_yaw": 0.5974709999999931,
          "cmd_pitch": -0.3708439999999679
        },
        {
          "t": 4460,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.01684,
          "real_pitch": 50.0356,
          "cmd_yaw": 0.5947909999999951,
          "cmd_pitch": -0.37084400000001055
        },
        {
          "t": 4480,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.01617,
          "real_pitch": 50.033590000000004,
          "cmd_yaw": 0.6014909999999901,
          "cmd_pitch": -0.36682400000001353
        },
        {
          "t": 4500,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.0155,
          "real_pitch": 50.032250000000005,
          "cmd_yaw": 0.5988109999999921,
          "cmd_pitch": -0.3628040000000165
        },
        {
          "t": 4520,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.014160000000004,
          "real_pitch": 50.03024,
          "cmd_yaw": 0.6001509999999911,
          "cmd_pitch": -0.3641440000000155
        },
        {
          "t": 4540,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.013490000000004,
          "real_pitch": 50.0289,
          "cmd_yaw": 0.6068509999999862,
          "cmd_pitch": -0.3561039999999646
        },
        {
          "t": 4560,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.012820000000005,
          "real_pitch": 50.02689,
          "cmd_yaw": 0.6041709999999881,
          "cmd_pitch": -0.35744400000000626
        },
        {
          "t": 4580,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.01215,
          "real_pitch": 50.02555,
          "cmd_yaw": 0.6055109999999871,
          "cmd_pitch": -0.3494040000000122
        },
        {
          "t": 4600,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.01148,
          "real_pitch": 50.024210000000004,
          "cmd_yaw": 0.606851000000043,
          "cmd_pitch": -0.3507440000000112
        },
        {
          "t": 4620,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.01081,
          "real_pitch": 50.022870000000005,
          "cmd_yaw": 0.6081909999999994,
          "cmd_pitch": -0.3480640000000132
        },
        {
          "t": 4640,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.01014,
          "real_pitch": 50.02153,
          "cmd_yaw": 0.6095309999999984,
          "cmd_pitch": -0.3453840000000152
        },
        {
          "t": 4660,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.01014,
          "real_pitch": 50.02086,
          "cmd_yaw": 0.6108709999999974,
          "cmd_pitch": -0.3427039999999603
        },
        {
          "t": 4680,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00947,
          "real_pitch": 50.01952,
          "cmd_yaw": 0.6068510000000004,
          "cmd_pitch": -0.34538400000000097
        },
        {
          "t": 4700,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.0088,
          "real_pitch": 50.01818,
          "cmd_yaw": 0.6122109999999964,
          "cmd_pitch": -0.3386840000000059
        },
        {
          "t": 4720,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00813,
          "real_pitch": 50.01751,
          "cmd_yaw": 0.6135509999999954,
          "cmd_pitch": -0.3360040000000079
        },
        {
          "t": 4740,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00813,
          "real_pitch": 50.01684,
          "cmd_yaw": 0.6148909999999944,
          "cmd_pitch": -0.3386840000000059
        },
        {
          "t": 4760,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00746,
          "real_pitch": 50.0155,
          "cmd_yaw": 0.6108709999999974,
          "cmd_pitch": -0.3373440000000069
        },
        {
          "t": 4780,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00746,
          "real_pitch": 50.01483,
          "cmd_yaw": 0.6162309999999934,
          "cmd_pitch": -0.3306440000000119
        },
        {
          "t": 4800,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00679,
          "real_pitch": 50.014160000000004,
          "cmd_yaw": 0.6122109999999964,
          "cmd_pitch": -0.3333240000000099
        },
        {
          "t": 4820,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00612,
          "real_pitch": 50.013490000000004,
          "cmd_yaw": 0.6175709999999924,
          "cmd_pitch": -0.3319840000000109
        },
        {
          "t": 4840,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00612,
          "real_pitch": 50.012820000000005,
          "cmd_yaw": 0.6189109999999914,
          "cmd_pitch": -0.3306440000000119
        },
        {
          "t": 4860,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00545,
          "real_pitch": 50.01215,
          "cmd_yaw": 0.6148909999999944,
          "cmd_pitch": -0.32930400000001286
        },
        {
          "t": 4880,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00545,
          "real_pitch": 50.01148,
          "cmd_yaw": 0.6202509999999904,
          "cmd_pitch": -0.327963999999957
        },
        {
          "t": 4900,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00545,
          "real_pitch": 50.01081,
          "cmd_yaw": 0.6162309999999934,
          "cmd_pitch": -0.32662400000000064
        },
        {
          "t": 4920,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.004780000000004,
          "real_pitch": 50.01014,
          "cmd_yaw": 0.6162309999999934,
          "cmd_pitch": -0.3252840000000016
        },
        {
          "t": 4940,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.004780000000004,
          "real_pitch": 50.00947,
          "cmd_yaw": 0.6215909999999895,
          "cmd_pitch": -0.3239440000000026
        },
        {
          "t": 4960,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.004110000000004,
          "real_pitch": 50.0088,
          "cmd_yaw": 0.6175709999999924,
          "cmd_pitch": -0.3226040000000036
        },
        {
          "t": 4980,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.004110000000004,
          "real_pitch": 50.0088,
          "cmd_yaw": 0.6229309999999885,
          "cmd_pitch": -0.3212640000000046
        },
        {
          "t": 5000,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.004110000000004,
          "real_pitch": 50.00813,
          "cmd_yaw": 0.6189109999999914,
          "cmd_pitch": -0.3252840000000016
        },
        {
          "t": 5020,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.003440000000005,
          "real_pitch": 50.00746,
          "cmd_yaw": 0.6189109999999914,
          "cmd_pitch": -0.3199240000000056
        },
        {
          "t": 5040,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.003440000000005,
          "real_pitch": 50.00746,
          "cmd_yaw": 0.6242709999999875,
          "cmd_pitch": -0.3185840000000066
        },
        {
          "t": 5060,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.003440000000005,
          "real_pitch": 50.00679,
          "cmd_yaw": 0.6202509999999904,
          "cmd_pitch": -0.3226040000000036
        },
        {
          "t": 5080,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.003440000000005,
          "real_pitch": 50.00612,
          "cmd_yaw": 0.6202509999999904,
          "cmd_pitch": -0.3172440000000076
        },
        {
          "t": 5100,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00277,
          "real_pitch": 50.00612,
          "cmd_yaw": 0.6202509999999904,
          "cmd_pitch": -0.31590400000000857
        },
        {
          "t": 5120,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00277,
          "real_pitch": 50.00545,
          "cmd_yaw": 0.6256110000000433,
          "cmd_pitch": -0.3199240000000056
        },
        {
          "t": 5140,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00277,
          "real_pitch": 50.00545,
          "cmd_yaw": 0.6215910000000037,
          "cmd_pitch": -0.31456400000000956
        },
        {
          "t": 5160,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00277,
          "real_pitch": 50.00545,
          "cmd_yaw": 0.6215910000000037,
          "cmd_pitch": -0.3185840000000066
        },
        {
          "t": 5180,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.0021,
          "real_pitch": 50.004780000000004,
          "cmd_yaw": 0.6215910000000037,
          "cmd_pitch": -0.3185840000000066
        },
        {
          "t": 5200,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.0021,
          "real_pitch": 50.004780000000004,
          "cmd_yaw": 0.6269509999999997,
          "cmd_pitch": -0.31322400000001055
        },
        {
          "t": 5220,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.0021,
          "real_pitch": 50.004110000000004,
          "cmd_yaw": 0.6229310000000027,
          "cmd_pitch": -0.3172440000000076
        },
        {
          "t": 5240,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.0021,
          "real_pitch": 50.004110000000004,
          "cmd_yaw": 0.6229310000000027,
          "cmd_pitch": -0.31188400000001154
        },
        {
          "t": 5260,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.0021,
          "real_pitch": 50.004110000000004,
          "cmd_yaw": 0.6229310000000027,
          "cmd_pitch": -0.31590400000000857
        },
        {
          "t": 5280,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.0021,
          "real_pitch": 50.003440000000005,
          "cmd_yaw": 0.6229310000000027,
          "cmd_pitch": -0.31590400000000857
        },
        {
          "t": 5300,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00143,
          "real_pitch": 50.003440000000005,
          "cmd_yaw": 0.6229310000000027,
          "cmd_pitch": -0.31054400000001253
        },
        {
          "t": 5320,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00143,
          "real_pitch": 50.003440000000005,
          "cmd_yaw": 0.6282909999999987,
          "cmd_pitch": -0.31456400000000956
        },
        {
          "t": 5340,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00143,
          "real_pitch": 50.003440000000005,
          "cmd_yaw": 0.6242710000000017,
          "cmd_pitch": -0.31456400000000956
        },
        {
          "t": 5360,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00143,
          "real_pitch": 50.00277,
          "cmd_yaw": 0.6242710000000017,
          "cmd_pitch": -0.31456400000000956
        },
        {
          "t": 5380,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00143,
          "real_pitch": 50.00277,
          "cmd_yaw": 0.6242710000000017,
          "cmd_pitch": -0.3092039999999567
        },
        {
          "t": 5400,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00143,
          "real_pitch": 50.00277,
          "cmd_yaw": 0.6242710000000017,
          "cmd_pitch": -0.31322399999999634
        },
        {
          "t": 5420,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00143,
          "real_pitch": 50.00277,
          "cmd_yaw": 0.6242710000000017,
          "cmd_pitch": -0.31322399999999634
        },
        {
          "t": 5440,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00143,
          "real_pitch": 50.0021,
          "cmd_yaw": 0.6242710000000017,
          "cmd_pitch": -0.31322399999999634
        },
        {
          "t": 5460,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00076,
          "real_pitch": 50.0021,
          "cmd_yaw": 0.6242710000000017,
          "cmd_pitch": -0.3078640000000003
        },
        {
          "t": 5480,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00076,
          "real_pitch": 50.0021,
          "cmd_yaw": 0.6296309999999977,
          "cmd_pitch": -0.31188399999999733
        },
        {
          "t": 5500,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00076,
          "real_pitch": 50.0021,
          "cmd_yaw": 0.6256110000000007,
          "cmd_pitch": -0.31188399999999733
        },
        {
          "t": 5520,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00076,
          "real_pitch": 50.0021,
          "cmd_yaw": 0.6256110000000007,
          "cmd_pitch": -0.31188399999999733
        },
        {
          "t": 5540,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00076,
          "real_pitch": 50.0021,
          "cmd_yaw": 0.6256110000000007,
          "cmd_pitch": -0.31188399999999733
        },
        {
          "t": 5560,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00076,
          "real_pitch": 50.00143,
          "cmd_yaw": 0.6256110000000007,
          "cmd_pitch": -0.31188399999999733
        },
        {
          "t": 5580,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00076,
          "real_pitch": 50.00143,
          "cmd_yaw": 0.6256110000000007,
          "cmd_pitch": -0.3065240000000013
        },
        {
          "t": 5600,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00076,
          "real_pitch": 50.00143,
          "cmd_yaw": 0.6256110000000007,
          "cmd_pitch": -0.3105439999999983
        },
        {
          "t": 5620,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00076,
          "real_pitch": 50.00143,
          "cmd_yaw": 0.6256110000000007,
          "cmd_pitch": -0.3105439999999983
        },
        {
          "t": 5640,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00076,
          "real_pitch": 50.00143,
          "cmd_yaw": 0.6256110000000007,
          "cmd_pitch": -0.3105439999999983
        },
        {
          "t": 5660,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00076,
          "real_pitch": 50.00143,
          "cmd_yaw": 0.6256110000000007,
          "cmd_pitch": -0.3105439999999983
        },
        {
          "t": 5680,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00076,
          "real_pitch": 50.00143,
          "cmd_yaw": 0.6256110000000007,
          "cmd_pitch": -0.3105439999999983
        },
        {
          "t": 5700,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00076,
          "real_pitch": 50.00143,
          "cmd_yaw": 0.6256110000000007,
          "cmd_pitch": -0.3105439999999983
        },
        {
          "t": 5720,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00076,
          "real_pitch": 50.00143,
          "cmd_yaw": 0.6256110000000007,
          "cmd_pitch": -0.3105439999999983
        },
        {
          "t": 5740,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00076,
          "real_pitch": 50.00076,
          "cmd_yaw": 0.6256110000000007,
          "cmd_pitch": -0.3105439999999983
        },
        {
          "t": 5760,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00076,
          "real_pitch": 50.00076,
          "cmd_yaw": 0.6256110000000007,
          "cmd_pitch": -0.3051840000000023
        },
        {
          "t": 5780,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00076,
          "real_pitch": 50.00076,
          "cmd_yaw": 0.6256110000000007,
          "cmd_pitch": -0.3092039999999993
        },
        {
          "t": 5800,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00076,
          "real_pitch": 50.00076,
          "cmd_yaw": 0.6256110000000007,
          "cmd_pitch": -0.3092039999999993
        },
        {
          "t": 5820,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00009,
          "real_pitch": 50.00076,
          "cmd_yaw": 0.6256110000000007,
          "cmd_pitch": -0.3092039999999993
        },
        {
          "t": 5840,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00009,
          "real_pitch": 50.00076,
          "cmd_yaw": 0.6309709999999967,
          "cmd_pitch": -0.3092039999999993
        },
        {
          "t": 5860,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00009,
          "real_pitch": 50.00076,
          "cmd_yaw": 0.6269509999999997,
          "cmd_pitch": -0.3092039999999993
        },
        {
          "t": 5880,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00009,
          "real_pitch": 50.00076,
          "cmd_yaw": 0.6269509999999997,
          "cmd_pitch": -0.3092039999999993
        },
        {
          "t": 5900,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00009,
          "real_pitch": 50.00076,
          "cmd_yaw": 0.6269509999999997,
          "cmd_pitch": -0.3092039999999993
        },
        {
          "t": 5920,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00009,
          "real_pitch": 50.00076,
          "cmd_yaw": 0.6269509999999997,
          "cmd_pitch": -0.3092039999999993
        },
        {
          "t": 5940,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00009,
          "real_pitch": 50.00076,
          "cmd_yaw": 0.6269509999999997,
          "cmd_pitch": -0.3092039999999993
        },
        {
          "t": 5960,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00009,
          "real_pitch": 50.00076,
          "cmd_yaw": 0.6269509999999997,
          "cmd_pitch": -0.3092039999999993
        },
        {
          "t": 5980,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00009,
          "real_pitch": 50.00076,
          "cmd_yaw": 0.6269509999999997,
          "cmd_pitch": -0.3092039999999993
        },
        {
          "t": 6000,
          "expected_yaw": 50,
          "expected_pitch": 50,
          "real_yaw": 50.00009,
          "real_pitch": 50.00076,
          "cmd_yaw": 0.6269509999999997,
          "cmd_pitch": -0.3092039999999993
        }
      ]
    },
    {
      "id": "d80_diag_pred",
      "name": "80° диагональ · кандидат ff_lead_pred",
      "cfg": {
        "stepDeg": 80,
        "diagonal": true,
        "controlLaw": "ff_lead_pred",
        "leadMs": 300,
        "durationMs": 6000
      },
      "notes": "Кандидат закона управления (опция R25), НЕ утверждённое исправление.",
      "metrics": {
        "overshootX": 1.47468,
        "overshootZ": 0.83483,
        "finalErrX": -0.00805,
        "finalErrZ": -0.00403,
        "cmdFlip": 3,
        "TV": 137.106831,
        "maxDeviationFromLine": 0.741911,
        "deviationAtMs": 1520,
        "numberOfZSignChanges": 2,
        "settleMs": 4800,
        "T_phys": 2997.666667
      },
      "theory": {
        "T_min": 2997.666667,
        "T_move": 2816.666667,
        "deadTimeMs": 181,
        "regime": "trapezoid",
        "a_eff": 200,
        "platform": "rk3588_mali"
      },
      "samples": [
        {
          "t": 0,
          "expected_yaw": 0,
          "expected_pitch": 0,
          "real_yaw": -0.01273,
          "real_pitch": 0.006030000000000001,
          "cmd_yaw": 0.627131,
          "cmd_pitch": -0.307684
        },
        {
          "t": 20,
          "expected_yaw": 0.04,
          "expected_pitch": 0.04,
          "real_yaw": -0.02479,
          "real_pitch": 0.012060000000000001,
          "cmd_yaw": 0.728971,
          "cmd_pitch": -0.355924
        },
        {
          "t": 40,
          "expected_yaw": 0.16,
          "expected_pitch": 0.16,
          "real_yaw": -0.03752,
          "real_pitch": 0.01876,
          "cmd_yaw": 0.749071,
          "cmd_pitch": -0.3679839999999999
        },
        {
          "t": 60,
          "expected_yaw": 0.36,
          "expected_pitch": 0.36,
          "real_yaw": -0.05025,
          "real_pitch": 0.02479,
          "cmd_yaw": 0.778551,
          "cmd_pitch": -0.3854040000000001
        },
        {
          "t": 80,
          "expected_yaw": 0.64,
          "expected_pitch": 0.64,
          "real_yaw": -0.06298000000000001,
          "real_pitch": 0.03082,
          "cmd_yaw": 0.9524408705420002,
          "cmd_pitch": -0.39344399999999985
        },
        {
          "t": 100,
          "expected_yaw": 1,
          "expected_pitch": 1,
          "real_yaw": -0.07437,
          "real_pitch": 0.03685,
          "cmd_yaw": 1.552440870542,
          "cmd_pitch": -0.4055039999999998
        },
        {
          "t": 120,
          "expected_yaw": 1.44,
          "expected_pitch": 1.44,
          "real_yaw": -0.08509,
          "real_pitch": 0.04154,
          "cmd_yaw": 2.152440870542,
          "cmd_pitch": 0.026343141996082453
        },
        {
          "t": 140,
          "expected_yaw": 1.9600000000000004,
          "expected_pitch": 1.9600000000000004,
          "real_yaw": -0.09313,
          "real_pitch": 0.04556,
          "cmd_yaw": 2.7524408705420003,
          "cmd_pitch": 0.6263431419960823
        },
        {
          "t": 160,
          "expected_yaw": 2.5500000000000003,
          "expected_pitch": 2.5500000000000003,
          "real_yaw": -0.09849000000000001,
          "real_pitch": 0.048240000000000005,
          "cmd_yaw": 3.3524408705420004,
          "cmd_pitch": 1.2263431419960824
        },
        {
          "t": 180,
          "expected_yaw": 3.15,
          "expected_pitch": 3.15,
          "real_yaw": -0.1005,
          "real_pitch": 0.04958,
          "cmd_yaw": 3.9524408705420004,
          "cmd_pitch": 1.8263431419960825
        },
        {
          "t": 200,
          "expected_yaw": 3.7500000000000004,
          "expected_pitch": 3.7500000000000004,
          "real_yaw": -0.09916,
          "real_pitch": 0.04891,
          "cmd_yaw": 4.552440870542001,
          "cmd_pitch": 2.4263431419960826
        },
        {
          "t": 220,
          "expected_yaw": 4.35,
          "expected_pitch": 4.35,
          "real_yaw": -0.09313,
          "real_pitch": 0.048240000000000005,
          "cmd_yaw": 5.152440870542001,
          "cmd_pitch": 3.0263431419960827
        },
        {
          "t": 240,
          "expected_yaw": 4.949999999999999,
          "expected_pitch": 4.949999999999999,
          "real_yaw": -0.08174000000000001,
          "real_pitch": 0.048240000000000005,
          "cmd_yaw": 5.752440870542,
          "cmd_pitch": 3.6263431419960828
        },
        {
          "t": 260,
          "expected_yaw": 5.550000000000001,
          "expected_pitch": 5.550000000000001,
          "real_yaw": -0.06298000000000001,
          "real_pitch": 0.051590000000000004,
          "cmd_yaw": 6.352440870542,
          "cmd_pitch": 4.226343141996082
        },
        {
          "t": 280,
          "expected_yaw": 6.15,
          "expected_pitch": 6.15,
          "real_yaw": -0.03484,
          "real_pitch": 0.0603,
          "cmd_yaw": 6.9524408705419996,
          "cmd_pitch": 4.826343141996082
        },
        {
          "t": 300,
          "expected_yaw": 6.75,
          "expected_pitch": 6.75,
          "real_yaw": 0.00335,
          "real_pitch": 0.07705000000000001,
          "cmd_yaw": 7.552440870541999,
          "cmd_pitch": 5.426343141996082
        },
        {
          "t": 320,
          "expected_yaw": 7.3500000000000005,
          "expected_pitch": 7.3500000000000005,
          "real_yaw": 0.0536,
          "real_pitch": 0.10385,
          "cmd_yaw": 8.152440870541998,
          "cmd_pitch": 6.026343141996081
        },
        {
          "t": 340,
          "expected_yaw": 7.950000000000001,
          "expected_pitch": 7.950000000000001,
          "real_yaw": 0.11591,
          "real_pitch": 0.14271,
          "cmd_yaw": 8.752440870542,
          "cmd_pitch": 6.626343141996081
        },
        {
          "t": 360,
          "expected_yaw": 8.55,
          "expected_pitch": 8.55,
          "real_yaw": 0.19028,
          "real_pitch": 0.19363,
          "cmd_yaw": 9.352440870541999,
          "cmd_pitch": 7.226343141996081
        },
        {
          "t": 380,
          "expected_yaw": 9.15,
          "expected_pitch": 9.15,
          "real_yaw": 0.27738,
          "real_pitch": 0.25728,
          "cmd_yaw": 9.952440870541999,
          "cmd_pitch": 7.82634314199608
        },
        {
          "t": 400,
          "expected_yaw": 9.75,
          "expected_pitch": 9.75,
          "real_yaw": 0.37654,
          "real_pitch": 0.33366,
          "cmd_yaw": 10.552440870541998,
          "cmd_pitch": 8.42634314199608
        },
        {
          "t": 420,
          "expected_yaw": 10.350000000000001,
          "expected_pitch": 10.350000000000001,
          "real_yaw": 0.48776,
          "real_pitch": 0.42210000000000003,
          "cmd_yaw": 11.152440870541998,
          "cmd_pitch": 9.02634314199608
        },
        {
          "t": 440,
          "expected_yaw": 10.950000000000001,
          "expected_pitch": 10.950000000000001,
          "real_yaw": 0.61037,
          "real_pitch": 0.5226000000000001,
          "cmd_yaw": 11.752440870541998,
          "cmd_pitch": 9.62634314199608
        },
        {
          "t": 460,
          "expected_yaw": 11.55,
          "expected_pitch": 11.55,
          "real_yaw": 0.74437,
          "real_pitch": 0.63382,
          "cmd_yaw": 12.352440870541997,
          "cmd_pitch": 10.226343141996079
        },
        {
          "t": 480,
          "expected_yaw": 12.149999999999999,
          "expected_pitch": 12.149999999999999,
          "real_yaw": 0.89043,
          "real_pitch": 0.75643,
          "cmd_yaw": 12.952440870541997,
          "cmd_pitch": 10.826343141996079
        },
        {
          "t": 500,
          "expected_yaw": 12.75,
          "expected_pitch": 12.75,
          "real_yaw": 1.0478800000000001,
          "real_pitch": 0.89043,
          "cmd_yaw": 13.552440870541997,
          "cmd_pitch": 11.426343141996078
        },
        {
          "t": 520,
          "expected_yaw": 13.35,
          "expected_pitch": 13.35,
          "real_yaw": 1.21672,
          "real_pitch": 1.03582,
          "cmd_yaw": 14.152440870541996,
          "cmd_pitch": 12.026343141996078
        },
        {
          "t": 540,
          "expected_yaw": 13.950000000000001,
          "expected_pitch": 13.950000000000001,
          "real_yaw": 1.39762,
          "real_pitch": 1.1926,
          "cmd_yaw": 14.752440870541996,
          "cmd_pitch": 12.626343141996077
        },
        {
          "t": 560,
          "expected_yaw": 14.55,
          "expected_pitch": 14.55,
          "real_yaw": 1.59058,
          "real_pitch": 1.36144,
          "cmd_yaw": 15.352440870541995,
          "cmd_pitch": 13.226343141996077
        },
        {
          "t": 580,
          "expected_yaw": 15.149999999999999,
          "expected_pitch": 15.149999999999999,
          "real_yaw": 1.7956,
          "real_pitch": 1.54301,
          "cmd_yaw": 15.952440870541995,
          "cmd_pitch": 13.826343141996077
        },
        {
          "t": 600,
          "expected_yaw": 15.749999999999998,
          "expected_pitch": 15.749999999999998,
          "real_yaw": 2.01268,
          "real_pitch": 1.73597,
          "cmd_yaw": 16.552440870541993,
          "cmd_pitch": 14.426343141996076
        },
        {
          "t": 620,
          "expected_yaw": 16.35,
          "expected_pitch": 16.35,
          "real_yaw": 2.24182,
          "real_pitch": 1.94099,
          "cmd_yaw": 17.152440870541994,
          "cmd_pitch": 15.026343141996076
        },
        {
          "t": 640,
          "expected_yaw": 16.95,
          "expected_pitch": 16.95,
          "real_yaw": 2.4830200000000002,
          "real_pitch": 2.15874,
          "cmd_yaw": 17.752440870541996,
          "cmd_pitch": 15.626343141996076
        },
        {
          "t": 660,
          "expected_yaw": 17.55,
          "expected_pitch": 17.55,
          "real_yaw": 2.7362800000000003,
          "real_pitch": 2.38788,
          "cmd_yaw": 18.352440870541997,
          "cmd_pitch": 16.22634314199608
        },
        {
          "t": 680,
          "expected_yaw": 18.15,
          "expected_pitch": 18.15,
          "real_yaw": 3.0016000000000003,
          "real_pitch": 2.62975,
          "cmd_yaw": 18.952440870542,
          "cmd_pitch": 16.82634314199608
        },
        {
          "t": 700,
          "expected_yaw": 18.749999999999996,
          "expected_pitch": 18.749999999999996,
          "real_yaw": 3.2783100000000003,
          "real_pitch": 2.88301,
          "cmd_yaw": 19.552440870542,
          "cmd_pitch": 17.42634314199608
        },
        {
          "t": 720,
          "expected_yaw": 19.349999999999998,
          "expected_pitch": 19.349999999999998,
          "real_yaw": 3.56775,
          "real_pitch": 3.14833,
          "cmd_yaw": 20.152440870542,
          "cmd_pitch": 18.026343141996083
        },
        {
          "t": 740,
          "expected_yaw": 19.95,
          "expected_pitch": 19.95,
          "real_yaw": 3.86925,
          "real_pitch": 3.42571,
          "cmd_yaw": 20.752440870542003,
          "cmd_pitch": 18.626343141996085
        },
        {
          "t": 760,
          "expected_yaw": 20.55,
          "expected_pitch": 20.55,
          "real_yaw": 4.18214,
          "real_pitch": 3.71515,
          "cmd_yaw": 21.352440870542004,
          "cmd_pitch": 19.226343141996086
        },
        {
          "t": 780,
          "expected_yaw": 21.15,
          "expected_pitch": 21.15,
          "real_yaw": 4.50709,
          "real_pitch": 4.01665,
          "cmd_yaw": 21.952440870542006,
          "cmd_pitch": 19.826343141996087
        },
        {
          "t": 800,
          "expected_yaw": 21.75,
          "expected_pitch": 21.75,
          "real_yaw": 4.8441,
          "real_pitch": 4.32954,
          "cmd_yaw": 22.552440870542007,
          "cmd_pitch": 20.42634314199609
        },
        {
          "t": 820,
          "expected_yaw": 22.349999999999998,
          "expected_pitch": 22.349999999999998,
          "real_yaw": 5.19317,
          "real_pitch": 4.65516,
          "cmd_yaw": 23.15244087054201,
          "cmd_pitch": 21.02634314199609
        },
        {
          "t": 840,
          "expected_yaw": 22.95,
          "expected_pitch": 22.95,
          "real_yaw": 5.5543000000000005,
          "real_pitch": 4.99217,
          "cmd_yaw": 23.75244087054201,
          "cmd_pitch": 21.62634314199609
        },
        {
          "t": 860,
          "expected_yaw": 23.549999999999997,
          "expected_pitch": 23.549999999999997,
          "real_yaw": 5.927490000000001,
          "real_pitch": 5.34124,
          "cmd_yaw": 24.35244087054201,
          "cmd_pitch": 22.226343141996093
        },
        {
          "t": 880,
          "expected_yaw": 24.15,
          "expected_pitch": 24.15,
          "real_yaw": 6.31274,
          "real_pitch": 5.7030400000000006,
          "cmd_yaw": 24.952440870542013,
          "cmd_pitch": 22.826343141996094
        },
        {
          "t": 900,
          "expected_yaw": 24.75,
          "expected_pitch": 24.75,
          "real_yaw": 6.71005,
          "real_pitch": 6.07623,
          "cmd_yaw": 25.552440870542014,
          "cmd_pitch": 23.426343141996096
        },
        {
          "t": 920,
          "expected_yaw": 25.35,
          "expected_pitch": 25.35,
          "real_yaw": 7.11875,
          "real_pitch": 6.46148,
          "cmd_yaw": 26.152440870542016,
          "cmd_pitch": 24.026343141996097
        },
        {
          "t": 940,
          "expected_yaw": 25.95,
          "expected_pitch": 25.95,
          "real_yaw": 7.54018,
          "real_pitch": 6.85879,
          "cmd_yaw": 26.752440870542017,
          "cmd_pitch": 24.6263431419961
        },
        {
          "t": 960,
          "expected_yaw": 26.549999999999997,
          "expected_pitch": 26.549999999999997,
          "real_yaw": 7.973,
          "real_pitch": 7.26816,
          "cmd_yaw": 27.35244087054202,
          "cmd_pitch": 25.2263431419961
        },
        {
          "t": 980,
          "expected_yaw": 27.15,
          "expected_pitch": 27.15,
          "real_yaw": 8.41855,
          "real_pitch": 7.68959,
          "cmd_yaw": 27.95244087054202,
          "cmd_pitch": 25.8263431419961
        },
        {
          "t": 1000,
          "expected_yaw": 27.75,
          "expected_pitch": 27.75,
          "real_yaw": 8.875490000000001,
          "real_pitch": 8.12241,
          "cmd_yaw": 28.55244087054202,
          "cmd_pitch": 26.426343141996103
        },
        {
          "t": 1020,
          "expected_yaw": 28.35,
          "expected_pitch": 28.35,
          "real_yaw": 9.34449,
          "real_pitch": 8.567960000000001,
          "cmd_yaw": 29.152440870542023,
          "cmd_pitch": 27.026343141996104
        },
        {
          "t": 1040,
          "expected_yaw": 28.95,
          "expected_pitch": 28.95,
          "real_yaw": 9.82555,
          "real_pitch": 9.02557,
          "cmd_yaw": 29.752440870542024,
          "cmd_pitch": 27.626343141996106
        },
        {
          "t": 1060,
          "expected_yaw": 29.55,
          "expected_pitch": 29.55,
          "real_yaw": 10.318670000000001,
          "real_pitch": 9.49457,
          "cmd_yaw": 30.352440870542026,
          "cmd_pitch": 28.226343141996107
        },
        {
          "t": 1080,
          "expected_yaw": 30.150000000000002,
          "expected_pitch": 30.150000000000002,
          "real_yaw": 10.82385,
          "real_pitch": 9.97563,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 28.82634314199611
        },
        {
          "t": 1100,
          "expected_yaw": 30.750000000000004,
          "expected_pitch": 30.750000000000004,
          "real_yaw": 11.341090000000001,
          "real_pitch": 10.46942,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.42634314199611
        },
        {
          "t": 1120,
          "expected_yaw": 31.35,
          "expected_pitch": 31.35,
          "real_yaw": 11.87039,
          "real_pitch": 10.9746,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1140,
          "expected_yaw": 31.949999999999996,
          "expected_pitch": 31.949999999999996,
          "real_yaw": 12.41175,
          "real_pitch": 11.49184,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1160,
          "expected_yaw": 32.55,
          "expected_pitch": 32.55,
          "real_yaw": 12.964500000000001,
          "real_pitch": 12.02114,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1180,
          "expected_yaw": 33.150000000000006,
          "expected_pitch": 33.150000000000006,
          "real_yaw": 13.52931,
          "real_pitch": 12.5625,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1200,
          "expected_yaw": 33.75,
          "expected_pitch": 33.75,
          "real_yaw": 14.104840000000001,
          "real_pitch": 13.115920000000001,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1220,
          "expected_yaw": 34.35,
          "expected_pitch": 34.35,
          "real_yaw": 14.68975,
          "real_pitch": 13.68073,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1240,
          "expected_yaw": 34.95,
          "expected_pitch": 34.95,
          "real_yaw": 15.281360000000001,
          "real_pitch": 14.256260000000001,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1260,
          "expected_yaw": 35.550000000000004,
          "expected_pitch": 35.550000000000004,
          "real_yaw": 15.876990000000001,
          "real_pitch": 14.84117,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1280,
          "expected_yaw": 36.150000000000006,
          "expected_pitch": 36.150000000000006,
          "real_yaw": 16.4753,
          "real_pitch": 15.432780000000001,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1300,
          "expected_yaw": 36.75000000000001,
          "expected_pitch": 36.75000000000001,
          "real_yaw": 17.073610000000002,
          "real_pitch": 16.02841,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1320,
          "expected_yaw": 37.35,
          "expected_pitch": 37.35,
          "real_yaw": 17.67259,
          "real_pitch": 16.62672,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1340,
          "expected_yaw": 37.95,
          "expected_pitch": 37.95,
          "real_yaw": 18.27023,
          "real_pitch": 17.2257,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1360,
          "expected_yaw": 38.550000000000004,
          "expected_pitch": 38.550000000000004,
          "real_yaw": 18.86787,
          "real_pitch": 17.82401,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1380,
          "expected_yaw": 39.15,
          "expected_pitch": 39.15,
          "real_yaw": 19.464840000000002,
          "real_pitch": 18.42232,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1400,
          "expected_yaw": 39.75,
          "expected_pitch": 39.75,
          "real_yaw": 20.06248,
          "real_pitch": 19.01996,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1420,
          "expected_yaw": 40.35,
          "expected_pitch": 40.35,
          "real_yaw": 20.66012,
          "real_pitch": 19.61693,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1440,
          "expected_yaw": 40.95,
          "expected_pitch": 40.95,
          "real_yaw": 21.25843,
          "real_pitch": 20.213900000000002,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1460,
          "expected_yaw": 41.550000000000004,
          "expected_pitch": 41.550000000000004,
          "real_yaw": 21.85808,
          "real_pitch": 20.81221,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1480,
          "expected_yaw": 42.150000000000006,
          "expected_pitch": 42.150000000000006,
          "real_yaw": 22.45773,
          "real_pitch": 21.41052,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1500,
          "expected_yaw": 42.75,
          "expected_pitch": 42.75,
          "real_yaw": 23.05805,
          "real_pitch": 22.0095,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1520,
          "expected_yaw": 43.35,
          "expected_pitch": 43.35,
          "real_yaw": 23.65837,
          "real_pitch": 22.60915,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1540,
          "expected_yaw": 43.95,
          "expected_pitch": 43.95,
          "real_yaw": 24.25869,
          "real_pitch": 23.20947,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1560,
          "expected_yaw": 44.550000000000004,
          "expected_pitch": 44.550000000000004,
          "real_yaw": 24.85901,
          "real_pitch": 23.80979,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1580,
          "expected_yaw": 45.150000000000006,
          "expected_pitch": 45.150000000000006,
          "real_yaw": 25.458660000000002,
          "real_pitch": 24.41011,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1600,
          "expected_yaw": 45.75000000000001,
          "expected_pitch": 45.75000000000001,
          "real_yaw": 26.058980000000002,
          "real_pitch": 25.01043,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1620,
          "expected_yaw": 46.35000000000001,
          "expected_pitch": 46.35000000000001,
          "real_yaw": 26.658630000000002,
          "real_pitch": 25.61075,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1640,
          "expected_yaw": 46.95,
          "expected_pitch": 46.95,
          "real_yaw": 27.25828,
          "real_pitch": 26.2104,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1660,
          "expected_yaw": 47.55,
          "expected_pitch": 47.55,
          "real_yaw": 27.85793,
          "real_pitch": 26.81072,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1680,
          "expected_yaw": 48.15,
          "expected_pitch": 48.15,
          "real_yaw": 28.45825,
          "real_pitch": 27.41037,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1700,
          "expected_yaw": 48.75,
          "expected_pitch": 48.75,
          "real_yaw": 29.0579,
          "real_pitch": 28.01002,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1720,
          "expected_yaw": 49.35,
          "expected_pitch": 49.35,
          "real_yaw": 29.65755,
          "real_pitch": 28.60967,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1740,
          "expected_yaw": 49.95,
          "expected_pitch": 49.95,
          "real_yaw": 30.25787,
          "real_pitch": 29.20999,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1760,
          "expected_yaw": 50.550000000000004,
          "expected_pitch": 50.550000000000004,
          "real_yaw": 30.85819,
          "real_pitch": 29.80964,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1780,
          "expected_yaw": 51.150000000000006,
          "expected_pitch": 51.150000000000006,
          "real_yaw": 31.45784,
          "real_pitch": 30.40996,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1800,
          "expected_yaw": 51.75000000000001,
          "expected_pitch": 51.75000000000001,
          "real_yaw": 32.05816,
          "real_pitch": 31.009610000000002,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1820,
          "expected_yaw": 52.35,
          "expected_pitch": 52.35,
          "real_yaw": 32.65781,
          "real_pitch": 31.609930000000002,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1840,
          "expected_yaw": 52.95,
          "expected_pitch": 52.95,
          "real_yaw": 33.25813,
          "real_pitch": 32.20958,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1860,
          "expected_yaw": 53.550000000000004,
          "expected_pitch": 53.550000000000004,
          "real_yaw": 33.85845,
          "real_pitch": 32.8099,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1880,
          "expected_yaw": 54.15,
          "expected_pitch": 54.15,
          "real_yaw": 34.4581,
          "real_pitch": 33.41022,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1900,
          "expected_yaw": 54.75,
          "expected_pitch": 54.75,
          "real_yaw": 35.05775,
          "real_pitch": 34.00987,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1920,
          "expected_yaw": 55.35,
          "expected_pitch": 55.35,
          "real_yaw": 35.65807,
          "real_pitch": 34.61019,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1940,
          "expected_yaw": 55.95,
          "expected_pitch": 55.95,
          "real_yaw": 36.25772,
          "real_pitch": 35.20984,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1960,
          "expected_yaw": 56.550000000000004,
          "expected_pitch": 56.550000000000004,
          "real_yaw": 36.85804,
          "real_pitch": 35.809490000000004,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1980,
          "expected_yaw": 57.150000000000006,
          "expected_pitch": 57.150000000000006,
          "real_yaw": 37.45836,
          "real_pitch": 36.40981,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2000,
          "expected_yaw": 57.75,
          "expected_pitch": 57.75,
          "real_yaw": 38.05801,
          "real_pitch": 37.009460000000004,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2020,
          "expected_yaw": 58.35,
          "expected_pitch": 58.35,
          "real_yaw": 38.65833,
          "real_pitch": 37.60978,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2040,
          "expected_yaw": 58.95,
          "expected_pitch": 58.95,
          "real_yaw": 39.25798,
          "real_pitch": 38.210100000000004,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2060,
          "expected_yaw": 59.550000000000004,
          "expected_pitch": 59.550000000000004,
          "real_yaw": 39.8583,
          "real_pitch": 38.80975,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2080,
          "expected_yaw": 60.150000000000006,
          "expected_pitch": 60.150000000000006,
          "real_yaw": 40.457950000000004,
          "real_pitch": 39.410070000000005,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2100,
          "expected_yaw": 60.75000000000001,
          "expected_pitch": 60.75000000000001,
          "real_yaw": 41.05827,
          "real_pitch": 40.00972,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2120,
          "expected_yaw": 61.35000000000001,
          "expected_pitch": 61.35000000000001,
          "real_yaw": 41.657920000000004,
          "real_pitch": 40.61004,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2140,
          "expected_yaw": 61.95,
          "expected_pitch": 61.95,
          "real_yaw": 42.25824,
          "real_pitch": 41.20969,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2160,
          "expected_yaw": 62.550000000000004,
          "expected_pitch": 62.550000000000004,
          "real_yaw": 42.857890000000005,
          "real_pitch": 41.81001,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2180,
          "expected_yaw": 63.150000000000006,
          "expected_pitch": 63.150000000000006,
          "real_yaw": 43.45821,
          "real_pitch": 42.40966,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2200,
          "expected_yaw": 63.75000000000001,
          "expected_pitch": 63.75000000000001,
          "real_yaw": 44.05786,
          "real_pitch": 43.00998,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2220,
          "expected_yaw": 64.35000000000001,
          "expected_pitch": 64.35000000000001,
          "real_yaw": 44.65818,
          "real_pitch": 43.60963,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2240,
          "expected_yaw": 64.95000000000002,
          "expected_pitch": 64.95000000000002,
          "real_yaw": 45.25783,
          "real_pitch": 44.20995,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2260,
          "expected_yaw": 65.55,
          "expected_pitch": 65.55,
          "real_yaw": 45.85815,
          "real_pitch": 44.8096,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2280,
          "expected_yaw": 66.15,
          "expected_pitch": 66.15,
          "real_yaw": 46.4578,
          "real_pitch": 45.40992,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2300,
          "expected_yaw": 66.75,
          "expected_pitch": 66.75,
          "real_yaw": 47.05812,
          "real_pitch": 46.009570000000004,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2320,
          "expected_yaw": 67.35,
          "expected_pitch": 67.35,
          "real_yaw": 47.65777,
          "real_pitch": 46.60989,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2340,
          "expected_yaw": 67.95,
          "expected_pitch": 67.95,
          "real_yaw": 48.25809,
          "real_pitch": 47.209540000000004,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2360,
          "expected_yaw": 68.55,
          "expected_pitch": 68.55,
          "real_yaw": 48.85774,
          "real_pitch": 47.80986,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2380,
          "expected_yaw": 69.15,
          "expected_pitch": 69.15,
          "real_yaw": 49.45806,
          "real_pitch": 48.409510000000004,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2400,
          "expected_yaw": 69.75,
          "expected_pitch": 69.75,
          "real_yaw": 50.05838,
          "real_pitch": 49.00983,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2420,
          "expected_yaw": 70.35,
          "expected_pitch": 70.35,
          "real_yaw": 50.658030000000004,
          "real_pitch": 49.609480000000005,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2440,
          "expected_yaw": 70.95,
          "expected_pitch": 70.95,
          "real_yaw": 51.25835,
          "real_pitch": 50.2098,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2460,
          "expected_yaw": 71.55,
          "expected_pitch": 71.55,
          "real_yaw": 51.858000000000004,
          "real_pitch": 50.810120000000005,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2480,
          "expected_yaw": 72.15,
          "expected_pitch": 72.15,
          "real_yaw": 52.45832,
          "real_pitch": 51.40977,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2500,
          "expected_yaw": 72.75,
          "expected_pitch": 72.75,
          "real_yaw": 53.057970000000005,
          "real_pitch": 52.010090000000005,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2520,
          "expected_yaw": 73.35000000000001,
          "expected_pitch": 73.35000000000001,
          "real_yaw": 53.65829,
          "real_pitch": 52.60974,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2540,
          "expected_yaw": 73.95,
          "expected_pitch": 73.95,
          "real_yaw": 54.257940000000005,
          "real_pitch": 53.21006,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2560,
          "expected_yaw": 74.55000000000001,
          "expected_pitch": 74.55000000000001,
          "real_yaw": 54.85826,
          "real_pitch": 53.80971,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2580,
          "expected_yaw": 75.15,
          "expected_pitch": 75.15,
          "real_yaw": 55.457910000000005,
          "real_pitch": 54.41003,
          "cmd_yaw": 30.26869099999999,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2600,
          "expected_yaw": 75.75,
          "expected_pitch": 75.75,
          "real_yaw": 56.05823,
          "real_pitch": 55.00968,
          "cmd_yaw": 29.66869099999999,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2620,
          "expected_yaw": 76.35000000000001,
          "expected_pitch": 76.35000000000001,
          "real_yaw": 56.65788,
          "real_pitch": 55.61,
          "cmd_yaw": 29.068690999999987,
          "cmd_pitch": 29.092316
        },
        {
          "t": 2640,
          "expected_yaw": 76.95,
          "expected_pitch": 76.95,
          "real_yaw": 57.2582,
          "real_pitch": 56.20965,
          "cmd_yaw": 28.468690999999986,
          "cmd_pitch": 28.492316
        },
        {
          "t": 2660,
          "expected_yaw": 77.55000000000001,
          "expected_pitch": 77.55000000000001,
          "real_yaw": 57.85785,
          "real_pitch": 56.80997,
          "cmd_yaw": 27.868690999999984,
          "cmd_pitch": 27.892315999999997
        },
        {
          "t": 2680,
          "expected_yaw": 78.13222222222224,
          "expected_pitch": 78.13222222222224,
          "real_yaw": 58.4575,
          "real_pitch": 57.409620000000004,
          "cmd_yaw": 27.268690999999983,
          "cmd_pitch": 27.292315999999996
        },
        {
          "t": 2700,
          "expected_yaw": 78.6388888888889,
          "expected_pitch": 78.6388888888889,
          "real_yaw": 59.05581,
          "real_pitch": 58.00994,
          "cmd_yaw": 26.66869099999998,
          "cmd_pitch": 26.692315999999995
        },
        {
          "t": 2720,
          "expected_yaw": 79.06555555555556,
          "expected_pitch": 79.06555555555556,
          "real_yaw": 59.65144,
          "real_pitch": 58.609590000000004,
          "cmd_yaw": 26.06869099999998,
          "cmd_pitch": 26.092315999999993
        },
        {
          "t": 2740,
          "expected_yaw": 79.41222222222223,
          "expected_pitch": 79.41222222222223,
          "real_yaw": 60.241040000000005,
          "real_pitch": 59.20656,
          "cmd_yaw": 25.46869099999998,
          "cmd_pitch": 25.49231599999999
        },
        {
          "t": 2760,
          "expected_yaw": 79.67888888888889,
          "expected_pitch": 79.67888888888889,
          "real_yaw": 60.82327,
          "real_pitch": 59.800850000000004,
          "cmd_yaw": 24.868690999999977,
          "cmd_pitch": 24.89231599999999
        },
        {
          "t": 2780,
          "expected_yaw": 79.86555555555556,
          "expected_pitch": 79.86555555555556,
          "real_yaw": 61.39612,
          "real_pitch": 60.38777,
          "cmd_yaw": 24.268690999999976,
          "cmd_pitch": 24.42487600000005
        },
        {
          "t": 2800,
          "expected_yaw": 79.97222222222223,
          "expected_pitch": 79.97222222222223,
          "real_yaw": 61.95691,
          "real_pitch": 60.96665,
          "cmd_yaw": 23.668690999999974,
          "cmd_pitch": 24.495255999999966
        },
        {
          "t": 2820,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 62.50564,
          "real_pitch": 61.53481,
          "cmd_yaw": 23.648571000000082,
          "cmd_pitch": 24.58573600000008
        },
        {
          "t": 2840,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 63.04231,
          "real_pitch": 62.09091,
          "cmd_yaw": 23.823470999999977,
          "cmd_pitch": 24.71373599999998
        },
        {
          "t": 2860,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 63.565580000000004,
          "real_pitch": 62.63495,
          "cmd_yaw": 24.022491000000066,
          "cmd_pitch": 24.87389600000007
        },
        {
          "t": 2880,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 64.07679,
          "real_pitch": 63.16626,
          "cmd_yaw": 24.256350999999945,
          "cmd_pitch": 25.058175999999957
        },
        {
          "t": 2900,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 64.57661,
          "real_pitch": 63.68551,
          "cmd_yaw": 24.50629099999997,
          "cmd_pitch": 25.27193599999998
        },
        {
          "t": 2920,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 65.06504,
          "real_pitch": 64.19605,
          "cmd_yaw": 24.774991000000064,
          "cmd_pitch": 25.50579600000007
        },
        {
          "t": 2940,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 65.54409,
          "real_pitch": 64.69922,
          "cmd_yaw": 25.066471000000014,
          "cmd_pitch": 25.73697599999998
        },
        {
          "t": 2960,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 66.01644,
          "real_pitch": 65.19904,
          "cmd_yaw": 25.364651000000073,
          "cmd_pitch": 25.9748560000001
        },
        {
          "t": 2980,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 66.48477,
          "real_pitch": 65.69819,
          "cmd_yaw": 25.517928777777804,
          "cmd_pitch": 26.053093777777857
        },
        {
          "t": 3000,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 66.95243,
          "real_pitch": 66.19935,
          "cmd_yaw": 25.1653887777778,
          "cmd_pitch": 25.61881377777777
        },
        {
          "t": 3020,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 67.42143,
          "real_pitch": 66.70386,
          "cmd_yaw": 24.607422111111028,
          "cmd_pitch": 25.01881377777777
        },
        {
          "t": 3040,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 67.89445,
          "real_pitch": 67.21239,
          "cmd_yaw": 24.007422111111026,
          "cmd_pitch": 24.418813777777768
        },
        {
          "t": 3060,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 68.37283000000001,
          "real_pitch": 67.72628,
          "cmd_yaw": 23.407422111111025,
          "cmd_pitch": 23.818813777777766
        },
        {
          "t": 3080,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 68.85657,
          "real_pitch": 68.24419,
          "cmd_yaw": 22.807422111111023,
          "cmd_pitch": 23.218813777777765
        },
        {
          "t": 3100,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 69.34567,
          "real_pitch": 68.76545,
          "cmd_yaw": 22.207422111111022,
          "cmd_pitch": 22.618813777777763
        },
        {
          "t": 3120,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 69.83812,
          "real_pitch": 69.28872,
          "cmd_yaw": 21.60742211111102,
          "cmd_pitch": 22.018813777777762
        },
        {
          "t": 3140,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 70.33057000000001,
          "real_pitch": 69.80998,
          "cmd_yaw": 21.00742211111102,
          "cmd_pitch": 21.41881377777776
        },
        {
          "t": 3160,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 70.819,
          "real_pitch": 70.32655,
          "cmd_yaw": 20.407422111111018,
          "cmd_pitch": 20.81881377777776
        },
        {
          "t": 3180,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 71.30073,
          "real_pitch": 70.83508,
          "cmd_yaw": 19.807422111111016,
          "cmd_pitch": 20.218813777777758
        },
        {
          "t": 3200,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 71.77241000000001,
          "real_pitch": 71.33356,
          "cmd_yaw": 19.207422111111015,
          "cmd_pitch": 19.618813777777756
        },
        {
          "t": 3220,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 72.23203000000001,
          "real_pitch": 71.81931,
          "cmd_yaw": 18.607422111111013,
          "cmd_pitch": 19.018813777777755
        },
        {
          "t": 3240,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 72.67892,
          "real_pitch": 72.293,
          "cmd_yaw": 18.007422111111012,
          "cmd_pitch": 18.418813777777753
        },
        {
          "t": 3260,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 73.11241,
          "real_pitch": 72.75329,
          "cmd_yaw": 17.40742211111101,
          "cmd_pitch": 17.818813777777752
        },
        {
          "t": 3280,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 73.53317,
          "real_pitch": 73.20152,
          "cmd_yaw": 16.80742211111101,
          "cmd_pitch": 17.21881377777775
        },
        {
          "t": 3300,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 73.94187000000001,
          "real_pitch": 73.63769,
          "cmd_yaw": 16.20742211111101,
          "cmd_pitch": 16.61881377777775
        },
        {
          "t": 3320,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 74.33918,
          "real_pitch": 74.0618,
          "cmd_yaw": 15.607422111111012,
          "cmd_pitch": 16.018813777777748
        },
        {
          "t": 3340,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 74.7251,
          "real_pitch": 74.47519,
          "cmd_yaw": 15.007422111111012,
          "cmd_pitch": 15.418813777777746
        },
        {
          "t": 3360,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 75.1003,
          "real_pitch": 74.87786,
          "cmd_yaw": 14.407422111111012,
          "cmd_pitch": 14.818813777777747
        },
        {
          "t": 3380,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 75.46478,
          "real_pitch": 75.26914000000001,
          "cmd_yaw": 13.807422111111013,
          "cmd_pitch": 14.218813777777747
        },
        {
          "t": 3400,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 75.81787,
          "real_pitch": 75.64903,
          "cmd_yaw": 13.207422111111013,
          "cmd_pitch": 13.618813777777747
        },
        {
          "t": 3420,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 76.1589,
          "real_pitch": 76.01753000000001,
          "cmd_yaw": 12.607422111111013,
          "cmd_pitch": 13.018813777777748
        },
        {
          "t": 3440,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 76.48854,
          "real_pitch": 76.37397,
          "cmd_yaw": 12.007422111111014,
          "cmd_pitch": 12.418813777777748
        },
        {
          "t": 3460,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 76.80612,
          "real_pitch": 76.71835,
          "cmd_yaw": 11.407422111111014,
          "cmd_pitch": 11.818813777777748
        },
        {
          "t": 3480,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 77.11164000000001,
          "real_pitch": 77.05067,
          "cmd_yaw": 10.807422111111014,
          "cmd_pitch": 11.218813777777749
        },
        {
          "t": 3500,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 77.40443,
          "real_pitch": 77.37026,
          "cmd_yaw": 10.207422111111015,
          "cmd_pitch": 10.61881377777775
        },
        {
          "t": 3520,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 77.68516,
          "real_pitch": 77.67846,
          "cmd_yaw": 9.607422111111015,
          "cmd_pitch": 10.01881377777775
        },
        {
          "t": 3540,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 77.95383,
          "real_pitch": 77.97393,
          "cmd_yaw": 9.007422111111016,
          "cmd_pitch": 9.41881377777775
        },
        {
          "t": 3560,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 78.21044,
          "real_pitch": 78.25734,
          "cmd_yaw": 8.407422111111016,
          "cmd_pitch": 8.81881377777775
        },
        {
          "t": 3580,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 78.45499000000001,
          "real_pitch": 78.52869,
          "cmd_yaw": 7.807422111111016,
          "cmd_pitch": 8.21881377777775
        },
        {
          "t": 3600,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 78.68815000000001,
          "real_pitch": 78.78865,
          "cmd_yaw": 7.207422111111017,
          "cmd_pitch": 7.618813777777751
        },
        {
          "t": 3620,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 78.90925,
          "real_pitch": 79.03655,
          "cmd_yaw": 6.607422111111017,
          "cmd_pitch": 7.018813777777751
        },
        {
          "t": 3640,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 79.11762,
          "real_pitch": 79.27239,
          "cmd_yaw": 6.007422111111017,
          "cmd_pitch": 6.418813777777752
        },
        {
          "t": 3660,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 79.31527,
          "real_pitch": 79.49617,
          "cmd_yaw": 5.407422111111018,
          "cmd_pitch": 5.818813777777752
        },
        {
          "t": 3680,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 79.50019,
          "real_pitch": 79.70856,
          "cmd_yaw": 4.807422111111018,
          "cmd_pitch": 5.218813777777752
        },
        {
          "t": 3700,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 79.67305,
          "real_pitch": 79.90822,
          "cmd_yaw": 4.2074221111110175,
          "cmd_pitch": 4.618813777777753
        },
        {
          "t": 3720,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 79.83452,
          "real_pitch": 80.09649,
          "cmd_yaw": 3.6074221111110174,
          "cmd_pitch": 4.018813777777753
        },
        {
          "t": 3740,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 79.98326,
          "real_pitch": 80.27203,
          "cmd_yaw": 3.0074221111110173,
          "cmd_pitch": 3.418813777777753
        },
        {
          "t": 3760,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.11994,
          "real_pitch": 80.43618000000001,
          "cmd_yaw": 2.4074221111110172,
          "cmd_pitch": 2.818813777777753
        },
        {
          "t": 3780,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.24523,
          "real_pitch": 80.58827000000001,
          "cmd_yaw": 1.8074221111110171,
          "cmd_pitch": 2.218813777777753
        },
        {
          "t": 3800,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.35779000000001,
          "real_pitch": 80.7283,
          "cmd_yaw": 1.2074221111110173,
          "cmd_pitch": 1.6188137777777527
        },
        {
          "t": 3820,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.45896,
          "real_pitch": 80.85560000000001,
          "cmd_yaw": 0.6074221111110173,
          "cmd_pitch": 1.0188137777777526
        },
        {
          "t": 3840,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.54807,
          "real_pitch": 80.97151000000001,
          "cmd_yaw": 0.0074221111110173155,
          "cmd_pitch": 0.4188137777777527
        },
        {
          "t": 3860,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.62512000000001,
          "real_pitch": 81.07536,
          "cmd_yaw": -0.5925778888889827,
          "cmd_pitch": -0.18118622222224728
        },
        {
          "t": 3880,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.69011,
          "real_pitch": 81.16782,
          "cmd_yaw": -1.0854090000001038,
          "cmd_pitch": -0.7811862222222472
        },
        {
          "t": 3900,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.74304000000001,
          "real_pitch": 81.24755,
          "cmd_yaw": -1.1430289999999759,
          "cmd_pitch": -1.3811862222222473
        },
        {
          "t": 3920,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.78391,
          "real_pitch": 81.31522,
          "cmd_yaw": -1.1765290000000364,
          "cmd_pitch": -1.9811862222222474
        },
        {
          "t": 3940,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.81272,
          "real_pitch": 81.3715,
          "cmd_yaw": -1.185909000000001,
          "cmd_pitch": -2.5811862222222475
        },
        {
          "t": 3960,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.83014,
          "real_pitch": 81.41505000000001,
          "cmd_yaw": -1.171168999999955,
          "cmd_pitch": -3.1811862222222476
        },
        {
          "t": 3980,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.83483,
          "real_pitch": 81.44721,
          "cmd_yaw": -1.1376690000000083,
          "cmd_pitch": -3.3990840000000784
        },
        {
          "t": 4000,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.8288,
          "real_pitch": 81.46731,
          "cmd_yaw": -1.0706689999999726,
          "cmd_pitch": -3.3950639999999392
        },
        {
          "t": 4020,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.81272,
          "real_pitch": 81.47468,
          "cmd_yaw": -0.994289000000029,
          "cmd_pitch": -3.3629039999999915
        },
        {
          "t": 4040,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.7886,
          "real_pitch": 81.47066000000001,
          "cmd_yaw": -0.9018289999999837,
          "cmd_pitch": -3.3012640000000655
        },
        {
          "t": 4060,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.75912,
          "real_pitch": 81.45458,
          "cmd_yaw": -0.8053490000000266,
          "cmd_pitch": -3.2248840000000367
        },
        {
          "t": 4080,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.72562,
          "real_pitch": 81.42711,
          "cmd_yaw": -0.7142289999999519,
          "cmd_pitch": -3.1203640000000004
        },
        {
          "t": 4100,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.69145,
          "real_pitch": 81.38892,
          "cmd_yaw": -0.6231090000000762,
          "cmd_pitch": -2.9970839999999495
        },
        {
          "t": 4120,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.65728,
          "real_pitch": 81.34135,
          "cmd_yaw": -0.5507489999999876,
          "cmd_pitch": -2.8563839999999967
        },
        {
          "t": 4140,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.62378,
          "real_pitch": 81.28775,
          "cmd_yaw": -0.4824089999999813,
          "cmd_pitch": -2.704964000000052
        },
        {
          "t": 4160,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.59229,
          "real_pitch": 81.23013,
          "cmd_yaw": -0.4194289999999711,
          "cmd_pitch": -2.5615839999999874
        },
        {
          "t": 4180,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.56214,
          "real_pitch": 81.17117,
          "cmd_yaw": -0.3685090000000656,
          "cmd_pitch": -2.4222240000000053
        },
        {
          "t": 4200,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.534,
          "real_pitch": 81.11288,
          "cmd_yaw": -0.31624899999996214,
          "cmd_pitch": -2.296264000000013
        },
        {
          "t": 4220,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.5072,
          "real_pitch": 81.05593,
          "cmd_yaw": -0.2720290000000517,
          "cmd_pitch": -2.183704000000011
        },
        {
          "t": 4240,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.48174,
          "real_pitch": 81.00166,
          "cmd_yaw": -0.2264689999999433,
          "cmd_pitch": -2.0778440000000042
        },
        {
          "t": 4260,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.45695,
          "real_pitch": 80.95007,
          "cmd_yaw": -0.18358900000003187,
          "cmd_pitch": -1.9853839999999874
        },
        {
          "t": 4280,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.43350000000001,
          "real_pitch": 80.90116,
          "cmd_yaw": -0.13802900000003715,
          "cmd_pitch": -1.8982839999999666
        },
        {
          "t": 4300,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.41072,
          "real_pitch": 80.85493,
          "cmd_yaw": -0.09916900000003748,
          "cmd_pitch": -1.8165440000000554
        },
        {
          "t": 4320,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.38928,
          "real_pitch": 80.81138,
          "cmd_yaw": -0.0576289999999261,
          "cmd_pitch": -1.7401639999999414
        },
        {
          "t": 4340,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.36851,
          "real_pitch": 80.76917,
          "cmd_yaw": -0.02278900000000872,
          "cmd_pitch": -1.6691440000000224
        },
        {
          "t": 4360,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.34908,
          "real_pitch": 80.72964,
          "cmd_yaw": 0.014730999999991945,
          "cmd_pitch": -1.592764000000022
        },
        {
          "t": 4380,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.33032,
          "real_pitch": 80.69145,
          "cmd_yaw": 0.045550999999997566,
          "cmd_pitch": -1.5297840000000118
        },
        {
          "t": 4400,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.3129,
          "real_pitch": 80.6546,
          "cmd_yaw": 0.0790510000000012,
          "cmd_pitch": -1.4614440000000055
        },
        {
          "t": 4420,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.29615,
          "real_pitch": 80.62043,
          "cmd_yaw": 0.1058510000000098,
          "cmd_pitch": -1.3957839999999972
        },
        {
          "t": 4440,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.28007000000001,
          "real_pitch": 80.58693000000001,
          "cmd_yaw": 0.1353310000000164,
          "cmd_pitch": -1.343523999999979
        },
        {
          "t": 4460,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.26533,
          "real_pitch": 80.55544,
          "cmd_yaw": 0.16347099999991033,
          "cmd_pitch": -1.2805440000000825
        },
        {
          "t": 4480,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.25126,
          "real_pitch": 80.52596,
          "cmd_yaw": 0.18491100000000815,
          "cmd_pitch": -1.229623999999978
        },
        {
          "t": 4500,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.23786,
          "real_pitch": 80.49782,
          "cmd_yaw": 0.20903100000001873,
          "cmd_pitch": -1.182723999999956
        },
        {
          "t": 4520,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.22513000000001,
          "real_pitch": 80.47102,
          "cmd_yaw": 0.2318110000000303,
          "cmd_pitch": -1.1344840000000485
        },
        {
          "t": 4540,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.21307,
          "real_pitch": 80.44623,
          "cmd_yaw": 0.25325099999992917,
          "cmd_pitch": -1.08892399999994
        },
        {
          "t": 4560,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.20168,
          "real_pitch": 80.42211,
          "cmd_yaw": 0.273351000000028,
          "cmd_pitch": -1.0514040000000247
        },
        {
          "t": 4580,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.19096,
          "real_pitch": 80.4,
          "cmd_yaw": 0.29211100000004253,
          "cmd_pitch": -1.007184000000029
        },
        {
          "t": 4600,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.18091,
          "real_pitch": 80.37856000000001,
          "cmd_yaw": 0.3095309999999444,
          "cmd_pitch": -0.9750240000000243
        },
        {
          "t": 4620,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.17086,
          "real_pitch": 80.35846000000001,
          "cmd_yaw": 0.32561100000004617,
          "cmd_pitch": -0.9361640000000246
        },
        {
          "t": 4640,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.16215,
          "real_pitch": 80.33903000000001,
          "cmd_yaw": 0.34571099999994603,
          "cmd_pitch": -0.90400400000002
        },
        {
          "t": 4660,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.15344,
          "real_pitch": 80.32094000000001,
          "cmd_yaw": 0.3550910000000528,
          "cmd_pitch": -0.8691640000000174
        },
        {
          "t": 4680,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.14540000000001,
          "real_pitch": 80.30419,
          "cmd_yaw": 0.37251099999995463,
          "cmd_pitch": -0.8410240000000098
        },
        {
          "t": 4700,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.13736,
          "real_pitch": 80.28744,
          "cmd_yaw": 0.3845709999999457,
          "cmd_pitch": -0.8155640000000002
        },
        {
          "t": 4720,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.12999,
          "real_pitch": 80.27203,
          "cmd_yaw": 0.4006510000000475,
          "cmd_pitch": -0.7820639999999965
        },
        {
          "t": 4740,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.12329,
          "real_pitch": 80.25796,
          "cmd_yaw": 0.4113709999999543,
          "cmd_pitch": -0.759283999999985
        },
        {
          "t": 4760,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.11659,
          "real_pitch": 80.24389000000001,
          "cmd_yaw": 0.42075100000006105,
          "cmd_pitch": -0.7391839999999714
        },
        {
          "t": 4780,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.11056,
          "real_pitch": 80.23116,
          "cmd_yaw": 0.43415099999996587,
          "cmd_pitch": -0.7110440000000775
        },
        {
          "t": 4800,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.10453,
          "real_pitch": 80.21843,
          "cmd_yaw": 0.4421909999999599,
          "cmd_pitch": -0.6936239999999767
        },
        {
          "t": 4820,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.0985,
          "real_pitch": 80.20704,
          "cmd_yaw": 0.4542510000000647,
          "cmd_pitch": -0.6681639999999671
        },
        {
          "t": 4840,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.09314,
          "real_pitch": 80.19565,
          "cmd_yaw": 0.4663109999999705,
          "cmd_pitch": -0.6534240000000633
        },
        {
          "t": 4860,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.08845000000001,
          "real_pitch": 80.18560000000001,
          "cmd_yaw": 0.47301099999996554,
          "cmd_pitch": -0.6306439999999665
        },
        {
          "t": 4880,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.08376,
          "real_pitch": 80.17555,
          "cmd_yaw": 0.4783709999999616,
          "cmd_pitch": -0.6185840000000606
        },
        {
          "t": 4900,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.07907,
          "real_pitch": 80.16617000000001,
          "cmd_yaw": 0.4877510000000683,
          "cmd_pitch": -0.5984839999999618
        },
        {
          "t": 4920,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.07505,
          "real_pitch": 80.15746,
          "cmd_yaw": 0.4971309999999761,
          "cmd_pitch": -0.583744000000058
        },
        {
          "t": 4940,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.07103000000001,
          "real_pitch": 80.14875,
          "cmd_yaw": 0.5011509999999731,
          "cmd_pitch": -0.5703439999999542
        },
        {
          "t": 4960,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.06701,
          "real_pitch": 80.14071,
          "cmd_yaw": 0.5091909999999672,
          "cmd_pitch": -0.5529240000000524
        },
        {
          "t": 4980,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.06366,
          "real_pitch": 80.13334,
          "cmd_yaw": 0.5172310000000749,
          "cmd_pitch": -0.5408639999999476
        },
        {
          "t": 5000,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.06031,
          "real_pitch": 80.12597000000001,
          "cmd_yaw": 0.5199109999999877,
          "cmd_pitch": -0.5301440000000408
        },
        {
          "t": 5020,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.05696,
          "real_pitch": 80.11927,
          "cmd_yaw": 0.5266109999999827,
          "cmd_pitch": -0.5154040000000517
        },
        {
          "t": 5040,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.05428,
          "real_pitch": 80.11324,
          "cmd_yaw": 0.5333109999999778,
          "cmd_pitch": -0.506023999999945
        },
        {
          "t": 5060,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.05093000000001,
          "real_pitch": 80.10721000000001,
          "cmd_yaw": 0.5346509999999768,
          "cmd_pitch": -0.4979840000000361
        },
        {
          "t": 5080,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.04825,
          "real_pitch": 80.10118,
          "cmd_yaw": 0.5453709999999689,
          "cmd_pitch": -0.48592400000004504
        },
        {
          "t": 5100,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.04557,
          "real_pitch": 80.09582,
          "cmd_yaw": 0.5467110000000815,
          "cmd_pitch": -0.4738639999999403
        },
        {
          "t": 5120,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.04356,
          "real_pitch": 80.09046000000001,
          "cmd_yaw": 0.5520709999999923,
          "cmd_pitch": -0.4671640000000305
        },
        {
          "t": 5140,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.04088,
          "real_pitch": 80.08577,
          "cmd_yaw": 0.5520709999999923,
          "cmd_pitch": -0.45644400000003843
        },
        {
          "t": 5160,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.03887,
          "real_pitch": 80.08108,
          "cmd_yaw": 0.5614509999999854,
          "cmd_pitch": -0.4510839999999287
        },
        {
          "t": 5180,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.03686,
          "real_pitch": 80.07706,
          "cmd_yaw": 0.5614509999999854,
          "cmd_pitch": -0.4417040000000209
        },
        {
          "t": 5200,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.03485,
          "real_pitch": 80.07304,
          "cmd_yaw": 0.5654709999999824,
          "cmd_pitch": -0.4376840000000239
        },
        {
          "t": 5220,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.03284000000001,
          "real_pitch": 80.06902000000001,
          "cmd_yaw": 0.5694909999999794,
          "cmd_pitch": -0.42964400000002984
        },
        {
          "t": 5240,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.03083000000001,
          "real_pitch": 80.065,
          "cmd_yaw": 0.5735109999999765,
          "cmd_pitch": -0.4216040000000358
        },
        {
          "t": 5260,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.02949000000001,
          "real_pitch": 80.06165,
          "cmd_yaw": 0.5775309999999735,
          "cmd_pitch": -0.41356399999992804
        },
        {
          "t": 5280,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.02815,
          "real_pitch": 80.0583,
          "cmd_yaw": 0.5761909999999745,
          "cmd_pitch": -0.4108840000000153
        },
        {
          "t": 5300,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.02614,
          "real_pitch": 80.05562,
          "cmd_yaw": 0.5788710000000862,
          "cmd_pitch": -0.40418400000002025
        },
        {
          "t": 5320,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.0248,
          "real_pitch": 80.05227000000001,
          "cmd_yaw": 0.586910999999995,
          "cmd_pitch": -0.40284400000002124
        },
        {
          "t": 5340,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.02346,
          "real_pitch": 80.04959000000001,
          "cmd_yaw": 0.585570999999996,
          "cmd_pitch": -0.39212400000002917
        },
        {
          "t": 5360,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.02212,
          "real_pitch": 80.04691,
          "cmd_yaw": 0.588250999999994,
          "cmd_pitch": -0.39078400000003016
        },
        {
          "t": 5380,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.02145,
          "real_pitch": 80.04423,
          "cmd_yaw": 0.590930999999992,
          "cmd_pitch": -0.38542399999992044
        },
        {
          "t": 5400,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.02011,
          "real_pitch": 80.04222,
          "cmd_yaw": 0.588250999999994,
          "cmd_pitch": -0.38006400000000967
        },
        {
          "t": 5420,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.01877,
          "real_pitch": 80.03954,
          "cmd_yaw": 0.594950999999989,
          "cmd_pitch": -0.38006400000000967
        },
        {
          "t": 5440,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.0181,
          "real_pitch": 80.03753,
          "cmd_yaw": 0.597630999999987,
          "cmd_pitch": -0.3706840000000166
        },
        {
          "t": 5460,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.01676,
          "real_pitch": 80.03552,
          "cmd_yaw": 0.594950999999989,
          "cmd_pitch": -0.3706840000000166
        },
        {
          "t": 5480,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.01609,
          "real_pitch": 80.03351,
          "cmd_yaw": 0.6016509999999841,
          "cmd_pitch": -0.3666640000000196
        },
        {
          "t": 5500,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.01542,
          "real_pitch": 80.03217000000001,
          "cmd_yaw": 0.598970999999986,
          "cmd_pitch": -0.36264400000002256
        },
        {
          "t": 5520,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.01475,
          "real_pitch": 80.03016000000001,
          "cmd_yaw": 0.600310999999985,
          "cmd_pitch": -0.36398400000002157
        },
        {
          "t": 5540,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.01341000000001,
          "real_pitch": 80.02882,
          "cmd_yaw": 0.6016509999999841,
          "cmd_pitch": -0.3559440000000275
        },
        {
          "t": 5560,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.01274000000001,
          "real_pitch": 80.02748,
          "cmd_yaw": 0.6083509999999791,
          "cmd_pitch": -0.35728399999991284
        },
        {
          "t": 5580,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.01207000000001,
          "real_pitch": 80.02547,
          "cmd_yaw": 0.6056709999999811,
          "cmd_pitch": -0.3546040000000001
        },
        {
          "t": 5600,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.01140000000001,
          "real_pitch": 80.02413,
          "cmd_yaw": 0.6070109999999801,
          "cmd_pitch": -0.34656400000000603
        },
        {
          "t": 5620,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.01073000000001,
          "real_pitch": 80.02279,
          "cmd_yaw": 0.6083509999999791,
          "cmd_pitch": -0.34790400000000504
        },
        {
          "t": 5640,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.01073000000001,
          "real_pitch": 80.02212,
          "cmd_yaw": 0.6096909999999781,
          "cmd_pitch": -0.345224000000007
        },
        {
          "t": 5660,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.01006,
          "real_pitch": 80.02078,
          "cmd_yaw": 0.6056709999999811,
          "cmd_pitch": -0.34790400000000504
        },
        {
          "t": 5680,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.00939,
          "real_pitch": 80.01944,
          "cmd_yaw": 0.6110310000000908,
          "cmd_pitch": -0.34120400000001
        },
        {
          "t": 5700,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.00872,
          "real_pitch": 80.01877,
          "cmd_yaw": 0.6123710000000046,
          "cmd_pitch": -0.338524000000012
        },
        {
          "t": 5720,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.00805,
          "real_pitch": 80.01743,
          "cmd_yaw": 0.6137110000000036,
          "cmd_pitch": -0.34120400000001
        },
        {
          "t": 5740,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.00805,
          "real_pitch": 80.01676,
          "cmd_yaw": 0.6150510000000026,
          "cmd_pitch": -0.33450400000001496
        },
        {
          "t": 5760,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.00738,
          "real_pitch": 80.01542,
          "cmd_yaw": 0.6110310000000055,
          "cmd_pitch": -0.337184000000013
        },
        {
          "t": 5780,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.00738,
          "real_pitch": 80.01475,
          "cmd_yaw": 0.6163910000000016,
          "cmd_pitch": -0.33048400000001793
        },
        {
          "t": 5800,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.00671,
          "real_pitch": 80.01408,
          "cmd_yaw": 0.6123710000000046,
          "cmd_pitch": -0.33316400000001595
        },
        {
          "t": 5820,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.00671,
          "real_pitch": 80.01341000000001,
          "cmd_yaw": 0.6177310000000006,
          "cmd_pitch": -0.33182400000001694
        },
        {
          "t": 5840,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.00604,
          "real_pitch": 80.01274000000001,
          "cmd_yaw": 0.6137110000000036,
          "cmd_pitch": -0.33048400000001793
        },
        {
          "t": 5860,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.00604,
          "real_pitch": 80.01207000000001,
          "cmd_yaw": 0.6190709999999996,
          "cmd_pitch": -0.3291440000000189
        },
        {
          "t": 5880,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.00537,
          "real_pitch": 80.01140000000001,
          "cmd_yaw": 0.6150510000000026,
          "cmd_pitch": -0.3278040000000199
        },
        {
          "t": 5900,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.00537,
          "real_pitch": 80.01073000000001,
          "cmd_yaw": 0.6204109999999986,
          "cmd_pitch": -0.3264640000000209
        },
        {
          "t": 5920,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.0047,
          "real_pitch": 80.01006,
          "cmd_yaw": 0.6163910000000016,
          "cmd_pitch": -0.3251240000000219
        },
        {
          "t": 5940,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.0047,
          "real_pitch": 80.00939,
          "cmd_yaw": 0.6217509999999976,
          "cmd_pitch": -0.3237839999999092
        },
        {
          "t": 5960,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.00403,
          "real_pitch": 80.00939,
          "cmd_yaw": 0.6177310000000006,
          "cmd_pitch": -0.32244399999999546
        },
        {
          "t": 5980,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.00403,
          "real_pitch": 80.00872,
          "cmd_yaw": 0.6230909999999966,
          "cmd_pitch": -0.3264639999999925
        },
        {
          "t": 6000,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.00403,
          "real_pitch": 80.00805,
          "cmd_yaw": 0.6190709999999996,
          "cmd_pitch": -0.32110399999999645
        }
      ]
    },
    {
      "id": "d80_diag_stress",
      "name": "80° диагональ · стресс Kp8/Kd3 (НЕ production)",
      "cfg": {
        "stepDeg": 80,
        "diagonal": true,
        "controlLaw": "ff_lead_pred",
        "leadMs": 160,
        "kp": 8,
        "kd": 3,
        "durationMs": 8000
      },
      "notes": "Модельный стресс с не-production коэффициентами Kp=8/Kd=3: демонстрация полного витка.",
      "metrics": {
        "overshootX": 15.97951,
        "overshootZ": 16.26292,
        "finalErrX": -10.59874,
        "finalErrZ": -10.77562,
        "cmdFlip": 5,
        "TV": 334.1293,
        "maxDeviationFromLine": 1.126605,
        "deviationAtMs": 1540,
        "numberOfZSignChanges": 3,
        "settleMs": -1,
        "T_phys": 2997.666667
      },
      "theory": {
        "T_min": 2997.666667,
        "T_move": 2816.666667,
        "deadTimeMs": 181,
        "regime": "trapezoid",
        "a_eff": 200,
        "platform": "rk3588_mali"
      },
      "samples": [
        {
          "t": 0,
          "expected_yaw": 0,
          "expected_pitch": 0,
          "real_yaw": -0.01273,
          "real_pitch": 0.006030000000000001,
          "cmd_yaw": 0.627131,
          "cmd_pitch": -0.307684
        },
        {
          "t": 20,
          "expected_yaw": 0.04,
          "expected_pitch": 0.04,
          "real_yaw": -0.02479,
          "real_pitch": 0.012060000000000001,
          "cmd_yaw": 0.767161,
          "cmd_pitch": -0.374014
        },
        {
          "t": 40,
          "expected_yaw": 0.16,
          "expected_pitch": 0.16,
          "real_yaw": -0.03752,
          "real_pitch": 0.01876,
          "cmd_yaw": 0.861631,
          "cmd_pitch": -0.4222539999999999
        },
        {
          "t": 60,
          "expected_yaw": 0.36,
          "expected_pitch": 0.36,
          "real_yaw": -0.05025,
          "real_pitch": 0.02479,
          "cmd_yaw": 0.9654809999999999,
          "cmd_pitch": -0.47786400000000007
        },
        {
          "t": 80,
          "expected_yaw": 0.64,
          "expected_pitch": 0.64,
          "real_yaw": -0.06298000000000001,
          "real_pitch": 0.03082,
          "cmd_yaw": 1.1257034157465202,
          "cmd_pitch": -0.5240939999999998
        },
        {
          "t": 100,
          "expected_yaw": 1,
          "expected_pitch": 1,
          "real_yaw": -0.07437,
          "real_pitch": 0.03685,
          "cmd_yaw": 1.72570341574652,
          "cmd_pitch": -0.5723339999999997
        },
        {
          "t": 120,
          "expected_yaw": 1.44,
          "expected_pitch": 1.44,
          "real_yaw": -0.08509,
          "real_pitch": 0.04154,
          "cmd_yaw": 2.32570341574652,
          "cmd_pitch": -0.3275952862825858
        },
        {
          "t": 140,
          "expected_yaw": 1.9600000000000004,
          "expected_pitch": 1.9600000000000004,
          "real_yaw": -0.09313,
          "real_pitch": 0.04556,
          "cmd_yaw": 2.9257034157465203,
          "cmd_pitch": 0.2724047137174142
        },
        {
          "t": 160,
          "expected_yaw": 2.5500000000000003,
          "expected_pitch": 2.5500000000000003,
          "real_yaw": -0.09782,
          "real_pitch": 0.048240000000000005,
          "cmd_yaw": 3.5257034157465204,
          "cmd_pitch": 0.872404713717414
        },
        {
          "t": 180,
          "expected_yaw": 3.15,
          "expected_pitch": 3.15,
          "real_yaw": -0.09849000000000001,
          "real_pitch": 0.048240000000000005,
          "cmd_yaw": 4.12570341574652,
          "cmd_pitch": 1.472404713717414
        },
        {
          "t": 200,
          "expected_yaw": 3.7500000000000004,
          "expected_pitch": 3.7500000000000004,
          "real_yaw": -0.09581,
          "real_pitch": 0.046900000000000004,
          "cmd_yaw": 4.725703415746521,
          "cmd_pitch": 2.072404713717414
        },
        {
          "t": 220,
          "expected_yaw": 4.35,
          "expected_pitch": 4.35,
          "real_yaw": -0.0871,
          "real_pitch": 0.04489,
          "cmd_yaw": 5.325703415746521,
          "cmd_pitch": 2.6724047137174143
        },
        {
          "t": 240,
          "expected_yaw": 4.949999999999999,
          "expected_pitch": 4.949999999999999,
          "real_yaw": -0.07303,
          "real_pitch": 0.04154,
          "cmd_yaw": 5.92570341574652,
          "cmd_pitch": 3.2724047137174144
        },
        {
          "t": 260,
          "expected_yaw": 5.550000000000001,
          "expected_pitch": 5.550000000000001,
          "real_yaw": -0.05025,
          "real_pitch": 0.040870000000000004,
          "cmd_yaw": 6.52570341574652,
          "cmd_pitch": 3.8724047137174145
        },
        {
          "t": 280,
          "expected_yaw": 6.15,
          "expected_pitch": 6.15,
          "real_yaw": -0.01876,
          "real_pitch": 0.04489,
          "cmd_yaw": 7.1257034157465196,
          "cmd_pitch": 4.472404713717414
        },
        {
          "t": 300,
          "expected_yaw": 6.75,
          "expected_pitch": 6.75,
          "real_yaw": 0.023450000000000002,
          "real_pitch": 0.05561,
          "cmd_yaw": 7.725703415746519,
          "cmd_pitch": 5.072404713717414
        },
        {
          "t": 320,
          "expected_yaw": 7.3500000000000005,
          "expected_pitch": 7.3500000000000005,
          "real_yaw": 0.07705000000000001,
          "real_pitch": 0.07571,
          "cmd_yaw": 8.325703415746519,
          "cmd_pitch": 5.672404713717413
        },
        {
          "t": 340,
          "expected_yaw": 7.950000000000001,
          "expected_pitch": 7.950000000000001,
          "real_yaw": 0.14271,
          "real_pitch": 0.1072,
          "cmd_yaw": 8.925703415746518,
          "cmd_pitch": 6.272404713717413
        },
        {
          "t": 360,
          "expected_yaw": 8.55,
          "expected_pitch": 8.55,
          "real_yaw": 0.22110000000000002,
          "real_pitch": 0.15075,
          "cmd_yaw": 9.525703415746518,
          "cmd_pitch": 6.872404713717413
        },
        {
          "t": 380,
          "expected_yaw": 9.15,
          "expected_pitch": 9.15,
          "real_yaw": 0.31088,
          "real_pitch": 0.2077,
          "cmd_yaw": 10.125703415746518,
          "cmd_pitch": 7.472404713717412
        },
        {
          "t": 400,
          "expected_yaw": 9.75,
          "expected_pitch": 9.75,
          "real_yaw": 0.41339000000000004,
          "real_pitch": 0.27671,
          "cmd_yaw": 10.725703415746517,
          "cmd_pitch": 8.072404713717413
        },
        {
          "t": 420,
          "expected_yaw": 10.350000000000001,
          "expected_pitch": 10.350000000000001,
          "real_yaw": 0.52796,
          "real_pitch": 0.35845,
          "cmd_yaw": 11.325703415746517,
          "cmd_pitch": 8.672404713717413
        },
        {
          "t": 440,
          "expected_yaw": 10.950000000000001,
          "expected_pitch": 10.950000000000001,
          "real_yaw": 0.6539200000000001,
          "real_pitch": 0.45158000000000004,
          "cmd_yaw": 11.925703415746517,
          "cmd_pitch": 9.272404713717412
        },
        {
          "t": 460,
          "expected_yaw": 11.55,
          "expected_pitch": 11.55,
          "real_yaw": 0.79127,
          "real_pitch": 0.5561,
          "cmd_yaw": 12.525703415746516,
          "cmd_pitch": 9.872404713717412
        },
        {
          "t": 480,
          "expected_yaw": 12.149999999999999,
          "expected_pitch": 12.149999999999999,
          "real_yaw": 0.9406800000000001,
          "real_pitch": 0.67201,
          "cmd_yaw": 13.125703415746516,
          "cmd_pitch": 10.472404713717411
        },
        {
          "t": 500,
          "expected_yaw": 12.75,
          "expected_pitch": 12.75,
          "real_yaw": 1.10148,
          "real_pitch": 0.7993100000000001,
          "cmd_yaw": 13.725703415746516,
          "cmd_pitch": 11.072404713717411
        },
        {
          "t": 520,
          "expected_yaw": 13.35,
          "expected_pitch": 13.35,
          "real_yaw": 1.27367,
          "real_pitch": 0.9380000000000001,
          "cmd_yaw": 14.325703415746515,
          "cmd_pitch": 11.67240471371741
        },
        {
          "t": 540,
          "expected_yaw": 13.950000000000001,
          "expected_pitch": 13.950000000000001,
          "real_yaw": 1.45792,
          "real_pitch": 1.08808,
          "cmd_yaw": 14.925703415746515,
          "cmd_pitch": 12.27240471371741
        },
        {
          "t": 560,
          "expected_yaw": 14.55,
          "expected_pitch": 14.55,
          "real_yaw": 1.65423,
          "real_pitch": 1.24955,
          "cmd_yaw": 15.525703415746515,
          "cmd_pitch": 12.87240471371741
        },
        {
          "t": 580,
          "expected_yaw": 15.149999999999999,
          "expected_pitch": 15.149999999999999,
          "real_yaw": 1.8626,
          "real_pitch": 1.42375,
          "cmd_yaw": 16.125703415746514,
          "cmd_pitch": 13.47240471371741
        },
        {
          "t": 600,
          "expected_yaw": 15.749999999999998,
          "expected_pitch": 15.749999999999998,
          "real_yaw": 2.0837,
          "real_pitch": 1.60934,
          "cmd_yaw": 16.725703415746512,
          "cmd_pitch": 14.07240471371741
        },
        {
          "t": 620,
          "expected_yaw": 16.35,
          "expected_pitch": 16.35,
          "real_yaw": 2.31619,
          "real_pitch": 1.80766,
          "cmd_yaw": 17.325703415746514,
          "cmd_pitch": 14.672404713717409
        },
        {
          "t": 640,
          "expected_yaw": 16.95,
          "expected_pitch": 16.95,
          "real_yaw": 2.56074,
          "real_pitch": 2.01804,
          "cmd_yaw": 17.925703415746515,
          "cmd_pitch": 15.272404713717409
        },
        {
          "t": 660,
          "expected_yaw": 17.55,
          "expected_pitch": 17.55,
          "real_yaw": 2.8173500000000002,
          "real_pitch": 2.2404800000000002,
          "cmd_yaw": 18.525703415746516,
          "cmd_pitch": 15.87240471371741
        },
        {
          "t": 680,
          "expected_yaw": 18.15,
          "expected_pitch": 18.15,
          "real_yaw": 3.08602,
          "real_pitch": 2.47498,
          "cmd_yaw": 19.125703415746518,
          "cmd_pitch": 16.472404713717413
        },
        {
          "t": 700,
          "expected_yaw": 18.749999999999996,
          "expected_pitch": 18.749999999999996,
          "real_yaw": 3.36675,
          "real_pitch": 2.72087,
          "cmd_yaw": 19.72570341574652,
          "cmd_pitch": 17.072404713717415
        },
        {
          "t": 720,
          "expected_yaw": 19.349999999999998,
          "expected_pitch": 19.349999999999998,
          "real_yaw": 3.6595400000000002,
          "real_pitch": 2.97949,
          "cmd_yaw": 20.32570341574652,
          "cmd_pitch": 17.672404713717416
        },
        {
          "t": 740,
          "expected_yaw": 19.95,
          "expected_pitch": 19.95,
          "real_yaw": 3.9643900000000003,
          "real_pitch": 3.2501700000000002,
          "cmd_yaw": 20.925703415746522,
          "cmd_pitch": 18.272404713717417
        },
        {
          "t": 760,
          "expected_yaw": 20.55,
          "expected_pitch": 20.55,
          "real_yaw": 4.28063,
          "real_pitch": 3.5322400000000003,
          "cmd_yaw": 21.525703415746523,
          "cmd_pitch": 18.87240471371742
        },
        {
          "t": 780,
          "expected_yaw": 21.15,
          "expected_pitch": 21.15,
          "real_yaw": 4.6096,
          "real_pitch": 3.8263700000000003,
          "cmd_yaw": 22.125703415746525,
          "cmd_pitch": 19.47240471371742
        },
        {
          "t": 800,
          "expected_yaw": 21.75,
          "expected_pitch": 21.75,
          "real_yaw": 4.94996,
          "real_pitch": 4.13256,
          "cmd_yaw": 22.725703415746526,
          "cmd_pitch": 20.07240471371742
        },
        {
          "t": 820,
          "expected_yaw": 22.349999999999998,
          "expected_pitch": 22.349999999999998,
          "real_yaw": 5.30238,
          "real_pitch": 4.45081,
          "cmd_yaw": 23.325703415746528,
          "cmd_pitch": 20.672404713717423
        },
        {
          "t": 840,
          "expected_yaw": 22.95,
          "expected_pitch": 22.95,
          "real_yaw": 5.66686,
          "real_pitch": 4.7811200000000005,
          "cmd_yaw": 23.92570341574653,
          "cmd_pitch": 21.272404713717425
        },
        {
          "t": 860,
          "expected_yaw": 23.549999999999997,
          "expected_pitch": 23.549999999999997,
          "real_yaw": 6.0434,
          "real_pitch": 5.12282,
          "cmd_yaw": 24.52570341574653,
          "cmd_pitch": 21.872404713717426
        },
        {
          "t": 880,
          "expected_yaw": 24.15,
          "expected_pitch": 24.15,
          "real_yaw": 6.432,
          "real_pitch": 5.477250000000001,
          "cmd_yaw": 25.125703415746532,
          "cmd_pitch": 22.472404713717427
        },
        {
          "t": 900,
          "expected_yaw": 24.75,
          "expected_pitch": 24.75,
          "real_yaw": 6.832660000000001,
          "real_pitch": 5.84374,
          "cmd_yaw": 25.725703415746533,
          "cmd_pitch": 23.07240471371743
        },
        {
          "t": 920,
          "expected_yaw": 25.35,
          "expected_pitch": 25.35,
          "real_yaw": 7.24538,
          "real_pitch": 6.221620000000001,
          "cmd_yaw": 26.325703415746535,
          "cmd_pitch": 23.67240471371743
        },
        {
          "t": 940,
          "expected_yaw": 25.95,
          "expected_pitch": 25.95,
          "real_yaw": 7.67016,
          "real_pitch": 6.61223,
          "cmd_yaw": 26.925703415746536,
          "cmd_pitch": 24.27240471371743
        },
        {
          "t": 960,
          "expected_yaw": 26.549999999999997,
          "expected_pitch": 26.549999999999997,
          "real_yaw": 8.107000000000001,
          "real_pitch": 7.01423,
          "cmd_yaw": 27.525703415746538,
          "cmd_pitch": 24.872404713717433
        },
        {
          "t": 980,
          "expected_yaw": 27.15,
          "expected_pitch": 27.15,
          "real_yaw": 8.55523,
          "real_pitch": 7.4282900000000005,
          "cmd_yaw": 28.12570341574654,
          "cmd_pitch": 25.472404713717435
        },
        {
          "t": 1000,
          "expected_yaw": 27.75,
          "expected_pitch": 27.75,
          "real_yaw": 9.01619,
          "real_pitch": 7.854410000000001,
          "cmd_yaw": 28.72570341574654,
          "cmd_pitch": 26.072404713717436
        },
        {
          "t": 1020,
          "expected_yaw": 28.35,
          "expected_pitch": 28.35,
          "real_yaw": 9.48854,
          "real_pitch": 8.29326,
          "cmd_yaw": 29.325703415746542,
          "cmd_pitch": 26.672404713717437
        },
        {
          "t": 1040,
          "expected_yaw": 28.95,
          "expected_pitch": 28.95,
          "real_yaw": 9.97295,
          "real_pitch": 8.743500000000001,
          "cmd_yaw": 29.925703415746543,
          "cmd_pitch": 27.27240471371744
        },
        {
          "t": 1060,
          "expected_yaw": 29.55,
          "expected_pitch": 29.55,
          "real_yaw": 10.46942,
          "real_pitch": 9.20513,
          "cmd_yaw": 30.525703415746545,
          "cmd_pitch": 27.87240471371744
        },
        {
          "t": 1080,
          "expected_yaw": 30.150000000000002,
          "expected_pitch": 30.150000000000002,
          "real_yaw": 10.97795,
          "real_pitch": 9.67949,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 28.47240471371744
        },
        {
          "t": 1100,
          "expected_yaw": 30.750000000000004,
          "expected_pitch": 30.750000000000004,
          "real_yaw": 11.49854,
          "real_pitch": 10.16591,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.072404713717443
        },
        {
          "t": 1120,
          "expected_yaw": 31.35,
          "expected_pitch": 31.35,
          "real_yaw": 12.03119,
          "real_pitch": 10.664390000000001,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.672404713717444
        },
        {
          "t": 1140,
          "expected_yaw": 31.949999999999996,
          "expected_pitch": 31.949999999999996,
          "real_yaw": 12.5759,
          "real_pitch": 11.17426,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1160,
          "expected_yaw": 32.55,
          "expected_pitch": 32.55,
          "real_yaw": 13.132670000000001,
          "real_pitch": 11.69619,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1180,
          "expected_yaw": 33.150000000000006,
          "expected_pitch": 33.150000000000006,
          "real_yaw": 13.70083,
          "real_pitch": 12.23085,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1200,
          "expected_yaw": 33.75,
          "expected_pitch": 33.75,
          "real_yaw": 14.27904,
          "real_pitch": 12.776900000000001,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1220,
          "expected_yaw": 34.35,
          "expected_pitch": 34.35,
          "real_yaw": 14.865960000000001,
          "real_pitch": 13.33501,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1240,
          "expected_yaw": 34.95,
          "expected_pitch": 34.95,
          "real_yaw": 15.45958,
          "real_pitch": 13.90518,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1260,
          "expected_yaw": 35.550000000000004,
          "expected_pitch": 35.550000000000004,
          "real_yaw": 16.055880000000002,
          "real_pitch": 14.48473,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1280,
          "expected_yaw": 36.150000000000006,
          "expected_pitch": 36.150000000000006,
          "real_yaw": 16.65486,
          "real_pitch": 15.07299,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1300,
          "expected_yaw": 36.75000000000001,
          "expected_pitch": 36.75000000000001,
          "real_yaw": 17.25384,
          "real_pitch": 15.66661,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1320,
          "expected_yaw": 37.35,
          "expected_pitch": 37.35,
          "real_yaw": 17.85215,
          "real_pitch": 16.26425,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1340,
          "expected_yaw": 37.95,
          "expected_pitch": 37.95,
          "real_yaw": 18.44979,
          "real_pitch": 16.862560000000002,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1360,
          "expected_yaw": 38.550000000000004,
          "expected_pitch": 38.550000000000004,
          "real_yaw": 19.047430000000002,
          "real_pitch": 17.46154,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1380,
          "expected_yaw": 39.15,
          "expected_pitch": 39.15,
          "real_yaw": 19.6444,
          "real_pitch": 18.05985,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1400,
          "expected_yaw": 39.75,
          "expected_pitch": 39.75,
          "real_yaw": 20.24204,
          "real_pitch": 18.65749,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1420,
          "expected_yaw": 40.35,
          "expected_pitch": 40.35,
          "real_yaw": 20.83968,
          "real_pitch": 19.25513,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1440,
          "expected_yaw": 40.95,
          "expected_pitch": 40.95,
          "real_yaw": 21.438660000000002,
          "real_pitch": 19.8521,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1460,
          "expected_yaw": 41.550000000000004,
          "expected_pitch": 41.550000000000004,
          "real_yaw": 22.03764,
          "real_pitch": 20.449740000000002,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1480,
          "expected_yaw": 42.150000000000006,
          "expected_pitch": 42.150000000000006,
          "real_yaw": 22.63729,
          "real_pitch": 21.04738,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1500,
          "expected_yaw": 42.75,
          "expected_pitch": 42.75,
          "real_yaw": 23.23761,
          "real_pitch": 21.64636,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1520,
          "expected_yaw": 43.35,
          "expected_pitch": 43.35,
          "real_yaw": 23.83793,
          "real_pitch": 22.246010000000002,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1540,
          "expected_yaw": 43.95,
          "expected_pitch": 43.95,
          "real_yaw": 24.43892,
          "real_pitch": 22.845660000000002,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1560,
          "expected_yaw": 44.550000000000004,
          "expected_pitch": 44.550000000000004,
          "real_yaw": 25.03857,
          "real_pitch": 23.445980000000002,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1580,
          "expected_yaw": 45.150000000000006,
          "expected_pitch": 45.150000000000006,
          "real_yaw": 25.63889,
          "real_pitch": 24.046300000000002,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1600,
          "expected_yaw": 45.75000000000001,
          "expected_pitch": 45.75000000000001,
          "real_yaw": 26.23854,
          "real_pitch": 24.646620000000002,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1620,
          "expected_yaw": 46.35000000000001,
          "expected_pitch": 46.35000000000001,
          "real_yaw": 26.83886,
          "real_pitch": 25.246940000000002,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1640,
          "expected_yaw": 46.95,
          "expected_pitch": 46.95,
          "real_yaw": 27.43851,
          "real_pitch": 25.847260000000002,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1660,
          "expected_yaw": 47.55,
          "expected_pitch": 47.55,
          "real_yaw": 28.03816,
          "real_pitch": 26.446910000000003,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1680,
          "expected_yaw": 48.15,
          "expected_pitch": 48.15,
          "real_yaw": 28.63781,
          "real_pitch": 27.04656,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1700,
          "expected_yaw": 48.75,
          "expected_pitch": 48.75,
          "real_yaw": 29.23813,
          "real_pitch": 27.64621,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1720,
          "expected_yaw": 49.35,
          "expected_pitch": 49.35,
          "real_yaw": 29.837780000000002,
          "real_pitch": 28.24653,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1740,
          "expected_yaw": 49.95,
          "expected_pitch": 49.95,
          "real_yaw": 30.438100000000002,
          "real_pitch": 28.84618,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1760,
          "expected_yaw": 50.550000000000004,
          "expected_pitch": 50.550000000000004,
          "real_yaw": 31.037750000000003,
          "real_pitch": 29.44583,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1780,
          "expected_yaw": 51.150000000000006,
          "expected_pitch": 51.150000000000006,
          "real_yaw": 31.638070000000003,
          "real_pitch": 30.04615,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1800,
          "expected_yaw": 51.75000000000001,
          "expected_pitch": 51.75000000000001,
          "real_yaw": 32.23839,
          "real_pitch": 30.6458,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1820,
          "expected_yaw": 52.35,
          "expected_pitch": 52.35,
          "real_yaw": 32.83804,
          "real_pitch": 31.24612,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1840,
          "expected_yaw": 52.95,
          "expected_pitch": 52.95,
          "real_yaw": 33.43836,
          "real_pitch": 31.84644,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1860,
          "expected_yaw": 53.550000000000004,
          "expected_pitch": 53.550000000000004,
          "real_yaw": 34.03801,
          "real_pitch": 32.44609,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1880,
          "expected_yaw": 54.15,
          "expected_pitch": 54.15,
          "real_yaw": 34.63833,
          "real_pitch": 33.04641,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1900,
          "expected_yaw": 54.75,
          "expected_pitch": 54.75,
          "real_yaw": 35.23798,
          "real_pitch": 33.64606,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1920,
          "expected_yaw": 55.35,
          "expected_pitch": 55.35,
          "real_yaw": 35.838300000000004,
          "real_pitch": 34.24638,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1940,
          "expected_yaw": 55.95,
          "expected_pitch": 55.95,
          "real_yaw": 36.43795,
          "real_pitch": 34.84603,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1960,
          "expected_yaw": 56.550000000000004,
          "expected_pitch": 56.550000000000004,
          "real_yaw": 37.038270000000004,
          "real_pitch": 35.44635,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 1980,
          "expected_yaw": 57.150000000000006,
          "expected_pitch": 57.150000000000006,
          "real_yaw": 37.63792,
          "real_pitch": 36.046,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2000,
          "expected_yaw": 57.75,
          "expected_pitch": 57.75,
          "real_yaw": 38.238240000000005,
          "real_pitch": 36.64632,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2020,
          "expected_yaw": 58.35,
          "expected_pitch": 58.35,
          "real_yaw": 38.83789,
          "real_pitch": 37.24597,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2040,
          "expected_yaw": 58.95,
          "expected_pitch": 58.95,
          "real_yaw": 39.43821,
          "real_pitch": 37.84629,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2060,
          "expected_yaw": 59.550000000000004,
          "expected_pitch": 59.550000000000004,
          "real_yaw": 40.03786,
          "real_pitch": 38.44594,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2080,
          "expected_yaw": 60.150000000000006,
          "expected_pitch": 60.150000000000006,
          "real_yaw": 40.63818,
          "real_pitch": 39.046260000000004,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2100,
          "expected_yaw": 60.75000000000001,
          "expected_pitch": 60.75000000000001,
          "real_yaw": 41.23783,
          "real_pitch": 39.64591,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2120,
          "expected_yaw": 61.35000000000001,
          "expected_pitch": 61.35000000000001,
          "real_yaw": 41.83815,
          "real_pitch": 40.246230000000004,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2140,
          "expected_yaw": 61.95,
          "expected_pitch": 61.95,
          "real_yaw": 42.4378,
          "real_pitch": 40.84655,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2160,
          "expected_yaw": 62.550000000000004,
          "expected_pitch": 62.550000000000004,
          "real_yaw": 43.03812,
          "real_pitch": 41.446200000000005,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2180,
          "expected_yaw": 63.150000000000006,
          "expected_pitch": 63.150000000000006,
          "real_yaw": 43.63777,
          "real_pitch": 42.04652,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2200,
          "expected_yaw": 63.75000000000001,
          "expected_pitch": 63.75000000000001,
          "real_yaw": 44.23809,
          "real_pitch": 42.64617,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2220,
          "expected_yaw": 64.35000000000001,
          "expected_pitch": 64.35000000000001,
          "real_yaw": 44.837740000000004,
          "real_pitch": 43.24649,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2240,
          "expected_yaw": 64.95000000000002,
          "expected_pitch": 64.95000000000002,
          "real_yaw": 45.43806,
          "real_pitch": 43.84614,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2260,
          "expected_yaw": 65.55,
          "expected_pitch": 65.55,
          "real_yaw": 46.038380000000004,
          "real_pitch": 44.44646,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2280,
          "expected_yaw": 66.15,
          "expected_pitch": 66.15,
          "real_yaw": 46.63803,
          "real_pitch": 45.04611,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2300,
          "expected_yaw": 66.75,
          "expected_pitch": 66.75,
          "real_yaw": 47.238350000000004,
          "real_pitch": 45.64643,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2320,
          "expected_yaw": 67.35,
          "expected_pitch": 67.35,
          "real_yaw": 47.838,
          "real_pitch": 46.24608,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2340,
          "expected_yaw": 67.95,
          "expected_pitch": 67.95,
          "real_yaw": 48.438320000000004,
          "real_pitch": 46.8464,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2360,
          "expected_yaw": 68.55,
          "expected_pitch": 68.55,
          "real_yaw": 49.03797,
          "real_pitch": 47.44605,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2380,
          "expected_yaw": 69.15,
          "expected_pitch": 69.15,
          "real_yaw": 49.638290000000005,
          "real_pitch": 48.04637,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2400,
          "expected_yaw": 69.75,
          "expected_pitch": 69.75,
          "real_yaw": 50.23794,
          "real_pitch": 48.64602,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2420,
          "expected_yaw": 70.35,
          "expected_pitch": 70.35,
          "real_yaw": 50.83826,
          "real_pitch": 49.246340000000004,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2440,
          "expected_yaw": 70.95,
          "expected_pitch": 70.95,
          "real_yaw": 51.43791,
          "real_pitch": 49.84599,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2460,
          "expected_yaw": 71.55,
          "expected_pitch": 71.55,
          "real_yaw": 52.03823,
          "real_pitch": 50.446310000000004,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2480,
          "expected_yaw": 72.15,
          "expected_pitch": 72.15,
          "real_yaw": 52.63788,
          "real_pitch": 51.04596,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2500,
          "expected_yaw": 72.75,
          "expected_pitch": 72.75,
          "real_yaw": 53.2382,
          "real_pitch": 51.646280000000004,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2520,
          "expected_yaw": 73.35000000000001,
          "expected_pitch": 73.35000000000001,
          "real_yaw": 53.83785,
          "real_pitch": 52.24593,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2540,
          "expected_yaw": 73.95,
          "expected_pitch": 73.95,
          "real_yaw": 54.43817,
          "real_pitch": 52.846250000000005,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2560,
          "expected_yaw": 74.55000000000001,
          "expected_pitch": 74.55000000000001,
          "real_yaw": 55.03782,
          "real_pitch": 53.4459,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2580,
          "expected_yaw": 75.15,
          "expected_pitch": 75.15,
          "real_yaw": 55.63814,
          "real_pitch": 54.046220000000005,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2600,
          "expected_yaw": 75.75,
          "expected_pitch": 75.75,
          "real_yaw": 56.237790000000004,
          "real_pitch": 54.64654,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2620,
          "expected_yaw": 76.35000000000001,
          "expected_pitch": 76.35000000000001,
          "real_yaw": 56.83811,
          "real_pitch": 55.24619,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2640,
          "expected_yaw": 76.95,
          "expected_pitch": 76.95,
          "real_yaw": 57.437760000000004,
          "real_pitch": 55.84651,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2660,
          "expected_yaw": 77.55000000000001,
          "expected_pitch": 77.55000000000001,
          "real_yaw": 58.03808,
          "real_pitch": 56.44616,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2680,
          "expected_yaw": 78.13222222222224,
          "expected_pitch": 78.13222222222224,
          "real_yaw": 58.638400000000004,
          "real_pitch": 57.04648,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2700,
          "expected_yaw": 78.6388888888889,
          "expected_pitch": 78.6388888888889,
          "real_yaw": 59.23805,
          "real_pitch": 57.64613,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2720,
          "expected_yaw": 79.06555555555556,
          "expected_pitch": 79.06555555555556,
          "real_yaw": 59.838370000000005,
          "real_pitch": 58.24645,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2740,
          "expected_yaw": 79.41222222222223,
          "expected_pitch": 79.41222222222223,
          "real_yaw": 60.43802,
          "real_pitch": 58.8461,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2760,
          "expected_yaw": 79.67888888888889,
          "expected_pitch": 79.67888888888889,
          "real_yaw": 61.038340000000005,
          "real_pitch": 59.44642,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2780,
          "expected_yaw": 79.86555555555556,
          "expected_pitch": 79.86555555555556,
          "real_yaw": 61.63799,
          "real_pitch": 60.04607,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2800,
          "expected_yaw": 79.97222222222223,
          "expected_pitch": 79.97222222222223,
          "real_yaw": 62.238310000000006,
          "real_pitch": 60.646390000000004,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2820,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 62.83796,
          "real_pitch": 61.24604,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2840,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 63.43828,
          "real_pitch": 61.846360000000004,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2860,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 64.03793,
          "real_pitch": 62.44601,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2880,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 64.63825,
          "real_pitch": 63.046330000000005,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2900,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 65.2379,
          "real_pitch": 63.64598,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2920,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 65.83822,
          "real_pitch": 64.2463,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2940,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 66.43787,
          "real_pitch": 64.84595,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2960,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 67.03819,
          "real_pitch": 65.44627,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 2980,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 67.63784,
          "real_pitch": 66.04592,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 3000,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 68.23816000000001,
          "real_pitch": 66.64624,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 3020,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 68.83781,
          "real_pitch": 67.24656,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 3040,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 69.43813,
          "real_pitch": 67.84621,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 3060,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 70.03778,
          "real_pitch": 68.44653,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 3080,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 70.63810000000001,
          "real_pitch": 69.04618,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 3100,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 71.23775,
          "real_pitch": 69.6465,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 3120,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 71.83807,
          "real_pitch": 70.24615,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 3140,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 72.43839,
          "real_pitch": 70.84647,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 3160,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 73.03804000000001,
          "real_pitch": 71.44612000000001,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 3180,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 73.63836,
          "real_pitch": 72.04644,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 3200,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 74.23801,
          "real_pitch": 72.64609,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 3220,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 74.83833,
          "real_pitch": 73.24641,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 3240,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 75.43798,
          "real_pitch": 73.84606000000001,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 3260,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 76.0383,
          "real_pitch": 74.44638,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 3280,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 76.63795,
          "real_pitch": 75.04603,
          "cmd_yaw": 30.519770999999913,
          "cmd_pitch": 29.692316
        },
        {
          "t": 3300,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 77.23827,
          "real_pitch": 75.64635,
          "cmd_yaw": 29.919770999999912,
          "cmd_pitch": 29.692316
        },
        {
          "t": 3320,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 77.83792,
          "real_pitch": 76.24600000000001,
          "cmd_yaw": 29.31977099999991,
          "cmd_pitch": 29.692316
        },
        {
          "t": 3340,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 78.43824000000001,
          "real_pitch": 76.84632,
          "cmd_yaw": 28.71977099999991,
          "cmd_pitch": 29.092316
        },
        {
          "t": 3360,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 79.03789,
          "real_pitch": 77.44597,
          "cmd_yaw": 28.119770999999908,
          "cmd_pitch": 28.492316
        },
        {
          "t": 3380,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 79.63821,
          "real_pitch": 78.04629,
          "cmd_yaw": 27.519770999999906,
          "cmd_pitch": 27.892315999999997
        },
        {
          "t": 3400,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.23719,
          "real_pitch": 78.64594,
          "cmd_yaw": 26.919770999999905,
          "cmd_pitch": 27.292315999999996
        },
        {
          "t": 3420,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.83416,
          "real_pitch": 79.24626,
          "cmd_yaw": 26.319770999999903,
          "cmd_pitch": 26.692315999999995
        },
        {
          "t": 3440,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 81.42644,
          "real_pitch": 79.84591,
          "cmd_yaw": 25.719770999999902,
          "cmd_pitch": 26.092315999999993
        },
        {
          "t": 3460,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 82.01269,
          "real_pitch": 80.44355,
          "cmd_yaw": 25.1197709999999,
          "cmd_pitch": 25.49231599999999
        },
        {
          "t": 3480,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 82.58956,
          "real_pitch": 81.03717,
          "cmd_yaw": 24.5197709999999,
          "cmd_pitch": 24.89231599999999
        },
        {
          "t": 3500,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 83.15504,
          "real_pitch": 81.62409000000001,
          "cmd_yaw": 23.919770999999898,
          "cmd_pitch": 24.29231599999999
        },
        {
          "t": 3520,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 83.70913,
          "real_pitch": 82.20297000000001,
          "cmd_yaw": 23.319770999999896,
          "cmd_pitch": 23.692315999999987
        },
        {
          "t": 3540,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 84.25116,
          "real_pitch": 82.77113,
          "cmd_yaw": 22.719770999999895,
          "cmd_pitch": 23.092315999999986
        },
        {
          "t": 3560,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 84.77979,
          "real_pitch": 83.3279,
          "cmd_yaw": 22.119770999999893,
          "cmd_pitch": 22.492315999999985
        },
        {
          "t": 3580,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 85.29636,
          "real_pitch": 83.87127000000001,
          "cmd_yaw": 21.519770999999892,
          "cmd_pitch": 21.892315999999983
        },
        {
          "t": 3600,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 85.80087,
          "real_pitch": 84.40258,
          "cmd_yaw": 20.91977099999989,
          "cmd_pitch": 21.292315999999982
        },
        {
          "t": 3620,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 86.29332000000001,
          "real_pitch": 84.92116,
          "cmd_yaw": 20.31977099999989,
          "cmd_pitch": 20.69231599999998
        },
        {
          "t": 3640,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 86.77505000000001,
          "real_pitch": 85.42768000000001,
          "cmd_yaw": 19.719770999999888,
          "cmd_pitch": 20.09231599999998
        },
        {
          "t": 3660,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 87.24472,
          "real_pitch": 85.92214,
          "cmd_yaw": 19.119770999999886,
          "cmd_pitch": 19.492315999999978
        },
        {
          "t": 3680,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 87.70367,
          "real_pitch": 86.40588,
          "cmd_yaw": 18.519770999999885,
          "cmd_pitch": 18.892315999999976
        },
        {
          "t": 3700,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 88.15123,
          "real_pitch": 86.87823,
          "cmd_yaw": 17.919770999999884,
          "cmd_pitch": 18.292315999999975
        },
        {
          "t": 3720,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 88.58673,
          "real_pitch": 87.33852,
          "cmd_yaw": 17.319770999999882,
          "cmd_pitch": 17.692315999999973
        },
        {
          "t": 3740,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 89.01017,
          "real_pitch": 87.78809,
          "cmd_yaw": 16.71977099999988,
          "cmd_pitch": 17.092315999999972
        },
        {
          "t": 3760,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 89.42155,
          "real_pitch": 88.2256,
          "cmd_yaw": 16.119770999999883,
          "cmd_pitch": 16.49231599999997
        },
        {
          "t": 3780,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 89.82087,
          "real_pitch": 88.65172,
          "cmd_yaw": 15.519770999999883,
          "cmd_pitch": 15.892315999999967
        },
        {
          "t": 3800,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 90.20813,
          "real_pitch": 89.06511,
          "cmd_yaw": 14.919770999999884,
          "cmd_pitch": 15.292315999999968
        },
        {
          "t": 3820,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 90.58333,
          "real_pitch": 89.46711,
          "cmd_yaw": 14.319770999999884,
          "cmd_pitch": 14.692315999999968
        },
        {
          "t": 3840,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 90.94647,
          "real_pitch": 89.85638,
          "cmd_yaw": 13.719770999999884,
          "cmd_pitch": 14.092315999999968
        },
        {
          "t": 3860,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 91.29755,
          "real_pitch": 90.23359,
          "cmd_yaw": 13.119770999999885,
          "cmd_pitch": 13.492315999999969
        },
        {
          "t": 3880,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 91.63657,
          "real_pitch": 90.59874,
          "cmd_yaw": 12.519770999999885,
          "cmd_pitch": 12.892315999999969
        },
        {
          "t": 3900,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 91.96353,
          "real_pitch": 90.95183,
          "cmd_yaw": 11.919770999999885,
          "cmd_pitch": 12.29231599999997
        },
        {
          "t": 3920,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 92.27843,
          "real_pitch": 91.29286,
          "cmd_yaw": 11.319770999999886,
          "cmd_pitch": 11.69231599999997
        },
        {
          "t": 3940,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 92.58194,
          "real_pitch": 91.6225,
          "cmd_yaw": 10.719770999999886,
          "cmd_pitch": 11.09231599999997
        },
        {
          "t": 3960,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 92.87339,
          "real_pitch": 91.93941000000001,
          "cmd_yaw": 10.119770999999886,
          "cmd_pitch": 10.49231599999997
        },
        {
          "t": 3980,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 93.15278,
          "real_pitch": 92.24493,
          "cmd_yaw": 9.519770999999887,
          "cmd_pitch": 9.89231599999997
        },
        {
          "t": 4000,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 93.42011000000001,
          "real_pitch": 92.53839,
          "cmd_yaw": 8.919770999999887,
          "cmd_pitch": 9.292315999999971
        },
        {
          "t": 4020,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 93.67538,
          "real_pitch": 92.81979,
          "cmd_yaw": 8.319770999999887,
          "cmd_pitch": 8.692315999999972
        },
        {
          "t": 4040,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 93.91859000000001,
          "real_pitch": 93.08913,
          "cmd_yaw": 7.719770999999888,
          "cmd_pitch": 8.092315999999972
        },
        {
          "t": 4060,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 94.14974000000001,
          "real_pitch": 93.34641,
          "cmd_yaw": 7.119770999999888,
          "cmd_pitch": 7.492315999999972
        },
        {
          "t": 4080,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 94.36883,
          "real_pitch": 93.59230000000001,
          "cmd_yaw": 6.5197709999998885,
          "cmd_pitch": 6.892315999999973
        },
        {
          "t": 4100,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 94.57586,
          "real_pitch": 93.82546,
          "cmd_yaw": 5.919770999999889,
          "cmd_pitch": 6.292315999999973
        },
        {
          "t": 4120,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 94.7715,
          "real_pitch": 94.04656,
          "cmd_yaw": 5.319770999999889,
          "cmd_pitch": 5.692315999999973
        },
        {
          "t": 4140,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 94.95441000000001,
          "real_pitch": 94.25627,
          "cmd_yaw": 4.71977099999989,
          "cmd_pitch": 5.092315999999974
        },
        {
          "t": 4160,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 95.12593,
          "real_pitch": 94.45325,
          "cmd_yaw": 4.119770999999889,
          "cmd_pitch": 4.492315999999974
        },
        {
          "t": 4180,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 95.28472000000001,
          "real_pitch": 94.63884,
          "cmd_yaw": 3.519770999999889,
          "cmd_pitch": 3.8923159999999744
        },
        {
          "t": 4200,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 95.43212,
          "real_pitch": 94.81237,
          "cmd_yaw": 2.919770999999889,
          "cmd_pitch": 3.2923159999999743
        },
        {
          "t": 4220,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 95.56746,
          "real_pitch": 94.97384000000001,
          "cmd_yaw": 2.319770999999889,
          "cmd_pitch": 2.692315999999974
        },
        {
          "t": 4240,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 95.69074,
          "real_pitch": 95.12325,
          "cmd_yaw": 1.7197709999998887,
          "cmd_pitch": 2.092315999999974
        },
        {
          "t": 4260,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 95.80196000000001,
          "real_pitch": 95.2606,
          "cmd_yaw": 1.1197709999998888,
          "cmd_pitch": 1.492315999999974
        },
        {
          "t": 4280,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 95.90112,
          "real_pitch": 95.38589,
          "cmd_yaw": 0.5197709999998888,
          "cmd_pitch": 0.8923159999999739
        },
        {
          "t": 4300,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 95.98822,
          "real_pitch": 95.49912,
          "cmd_yaw": -0.08022900000011113,
          "cmd_pitch": 0.292315999999974
        },
        {
          "t": 4320,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 96.06326,
          "real_pitch": 95.60029,
          "cmd_yaw": -0.6802290000001111,
          "cmd_pitch": -0.307684000000026
        },
        {
          "t": 4340,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 96.12691000000001,
          "real_pitch": 95.69007,
          "cmd_yaw": -1.2802290000001113,
          "cmd_pitch": -0.9076840000000259
        },
        {
          "t": 4360,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 96.17783,
          "real_pitch": 95.76712,
          "cmd_yaw": -1.8802290000001114,
          "cmd_pitch": -1.507684000000026
        },
        {
          "t": 4380,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 96.21736,
          "real_pitch": 95.83278,
          "cmd_yaw": -2.4802290000001115,
          "cmd_pitch": -2.107684000000026
        },
        {
          "t": 4400,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 96.24416000000001,
          "real_pitch": 95.88638,
          "cmd_yaw": -3.0802290000001116,
          "cmd_pitch": -2.707684000000026
        },
        {
          "t": 4420,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 96.25957,
          "real_pitch": 95.92725,
          "cmd_yaw": -3.680229000000111,
          "cmd_pitch": -3.3076840000000263
        },
        {
          "t": 4440,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 96.26292000000001,
          "real_pitch": 95.95673000000001,
          "cmd_yaw": -4.28022900000011,
          "cmd_pitch": -3.9076840000000264
        },
        {
          "t": 4460,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 96.25421,
          "real_pitch": 95.97415000000001,
          "cmd_yaw": -4.88022900000011,
          "cmd_pitch": -4.507684000000026
        },
        {
          "t": 4480,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 96.23344,
          "real_pitch": 95.97951,
          "cmd_yaw": -5.48022900000011,
          "cmd_pitch": -5.107684000000026
        },
        {
          "t": 4500,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 96.20061,
          "real_pitch": 95.97281000000001,
          "cmd_yaw": -6.080229000000109,
          "cmd_pitch": -5.707684000000025
        },
        {
          "t": 4520,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 96.15572,
          "real_pitch": 95.95405000000001,
          "cmd_yaw": -6.680229000000109,
          "cmd_pitch": -6.307684000000025
        },
        {
          "t": 4540,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 96.09877,
          "real_pitch": 95.9239,
          "cmd_yaw": -7.280229000000109,
          "cmd_pitch": -6.907684000000025
        },
        {
          "t": 4560,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 96.03043000000001,
          "real_pitch": 95.88102,
          "cmd_yaw": -7.880229000000108,
          "cmd_pitch": -7.507684000000024
        },
        {
          "t": 4580,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 95.94936,
          "real_pitch": 95.82675,
          "cmd_yaw": -8.480229000000108,
          "cmd_pitch": -8.107684000000024
        },
        {
          "t": 4600,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 95.85690000000001,
          "real_pitch": 95.75975,
          "cmd_yaw": -9.080229000000108,
          "cmd_pitch": -8.707684000000024
        },
        {
          "t": 4620,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 95.75171,
          "real_pitch": 95.68136,
          "cmd_yaw": -9.680229000000107,
          "cmd_pitch": -9.307684000000023
        },
        {
          "t": 4640,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 95.63513,
          "real_pitch": 95.59091000000001,
          "cmd_yaw": -10.280229000000107,
          "cmd_pitch": -9.907684000000023
        },
        {
          "t": 4660,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 95.50649,
          "real_pitch": 95.48773,
          "cmd_yaw": -10.880229000000107,
          "cmd_pitch": -10.507684000000022
        },
        {
          "t": 4680,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 95.36579,
          "real_pitch": 95.37316,
          "cmd_yaw": -11.480229000000106,
          "cmd_pitch": -11.107684000000022
        },
        {
          "t": 4700,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 95.21303,
          "real_pitch": 95.24653,
          "cmd_yaw": -12.080229000000106,
          "cmd_pitch": -11.707684000000022
        },
        {
          "t": 4720,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 95.04821,
          "real_pitch": 95.10784000000001,
          "cmd_yaw": -12.680229000000105,
          "cmd_pitch": -12.307684000000021
        },
        {
          "t": 4740,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 94.87133,
          "real_pitch": 94.95776000000001,
          "cmd_yaw": -13.280229000000105,
          "cmd_pitch": -12.907684000000021
        },
        {
          "t": 4760,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 94.68239,
          "real_pitch": 94.79495,
          "cmd_yaw": -13.880229000000105,
          "cmd_pitch": -13.50768400000002
        },
        {
          "t": 4780,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 94.48206,
          "real_pitch": 94.62008,
          "cmd_yaw": -14.480229000000104,
          "cmd_pitch": -14.10768400000002
        },
        {
          "t": 4800,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 94.269,
          "real_pitch": 94.43382,
          "cmd_yaw": -15.080229000000104,
          "cmd_pitch": -14.70768400000002
        },
        {
          "t": 4820,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 94.04388,
          "real_pitch": 94.23483,
          "cmd_yaw": -15.680229000000105,
          "cmd_pitch": -15.30768400000002
        },
        {
          "t": 4840,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 93.80737,
          "real_pitch": 94.02445,
          "cmd_yaw": -16.28022900000011,
          "cmd_pitch": -15.90768400000002
        },
        {
          "t": 4860,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 93.5588,
          "real_pitch": 93.80201000000001,
          "cmd_yaw": -16.88022900000011,
          "cmd_pitch": -16.50768400000002
        },
        {
          "t": 4880,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 93.29817,
          "real_pitch": 93.56684,
          "cmd_yaw": -17.48022900000011,
          "cmd_pitch": -17.10768400000002
        },
        {
          "t": 4900,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 93.02481,
          "real_pitch": 93.32028,
          "cmd_yaw": -18.080229000000113,
          "cmd_pitch": -17.70768400000002
        },
        {
          "t": 4920,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 92.74006,
          "real_pitch": 93.06166,
          "cmd_yaw": -18.680229000000114,
          "cmd_pitch": -18.307684000000023
        },
        {
          "t": 4940,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 92.44325,
          "real_pitch": 92.79098,
          "cmd_yaw": -19.280229000000116,
          "cmd_pitch": -18.907684000000025
        },
        {
          "t": 4960,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 92.13505,
          "real_pitch": 92.50891,
          "cmd_yaw": -19.880229000000117,
          "cmd_pitch": -19.507684000000026
        },
        {
          "t": 4980,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 91.81412,
          "real_pitch": 92.21411,
          "cmd_yaw": -20.48022900000012,
          "cmd_pitch": -20.107684000000027
        },
        {
          "t": 5000,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 91.48113000000001,
          "real_pitch": 91.90725,
          "cmd_yaw": -21.08022900000012,
          "cmd_pitch": -20.70768400000003
        },
        {
          "t": 5020,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 91.13675,
          "real_pitch": 91.589,
          "cmd_yaw": -21.68022900000012,
          "cmd_pitch": -21.30768400000003
        },
        {
          "t": 5040,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 90.77964,
          "real_pitch": 91.25802,
          "cmd_yaw": -22.280229000000123,
          "cmd_pitch": -21.90768400000003
        },
        {
          "t": 5060,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 90.41114,
          "real_pitch": 90.91565,
          "cmd_yaw": -22.880229000000124,
          "cmd_pitch": -22.507684000000033
        },
        {
          "t": 5080,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 90.02991,
          "real_pitch": 90.56055,
          "cmd_yaw": -23.480229000000126,
          "cmd_pitch": -23.107684000000035
        },
        {
          "t": 5100,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 89.63729000000001,
          "real_pitch": 90.19406000000001,
          "cmd_yaw": -24.080229000000127,
          "cmd_pitch": -23.707684000000036
        },
        {
          "t": 5120,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 89.23261000000001,
          "real_pitch": 89.81551,
          "cmd_yaw": -24.68022900000013,
          "cmd_pitch": -24.307684000000037
        },
        {
          "t": 5140,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 88.81587,
          "real_pitch": 89.42490000000001,
          "cmd_yaw": -25.28022900000013,
          "cmd_pitch": -24.90768400000004
        },
        {
          "t": 5160,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 88.38707000000001,
          "real_pitch": 89.02223000000001,
          "cmd_yaw": -25.88022900000013,
          "cmd_pitch": -25.50768400000004
        },
        {
          "t": 5180,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 87.94621000000001,
          "real_pitch": 88.6075,
          "cmd_yaw": -26.480229000000133,
          "cmd_pitch": -26.10768400000004
        },
        {
          "t": 5200,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 87.49329,
          "real_pitch": 88.18138,
          "cmd_yaw": -27.080229000000134,
          "cmd_pitch": -26.707684000000043
        },
        {
          "t": 5220,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 87.02898,
          "real_pitch": 87.74253,
          "cmd_yaw": -27.680229000000136,
          "cmd_pitch": -27.307684000000044
        },
        {
          "t": 5240,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 86.55194,
          "real_pitch": 87.29162000000001,
          "cmd_yaw": -28.280229000000137,
          "cmd_pitch": -27.907684000000046
        },
        {
          "t": 5260,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 86.06351000000001,
          "real_pitch": 86.82932000000001,
          "cmd_yaw": -28.88022900000014,
          "cmd_pitch": -28.507684000000047
        },
        {
          "t": 5280,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 85.56235000000001,
          "real_pitch": 86.35429,
          "cmd_yaw": -29.372869,
          "cmd_pitch": -29.10768400000005
        },
        {
          "t": 5300,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 85.0498,
          "real_pitch": 85.86787,
          "cmd_yaw": -29.372869,
          "cmd_pitch": -29.70768400000005
        },
        {
          "t": 5320,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 84.52519000000001,
          "real_pitch": 85.36939000000001,
          "cmd_yaw": -29.372869,
          "cmd_pitch": -30.307684
        },
        {
          "t": 5340,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 83.98785000000001,
          "real_pitch": 84.85885,
          "cmd_yaw": -29.372869,
          "cmd_pitch": -30.307684
        },
        {
          "t": 5360,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 83.43912,
          "real_pitch": 84.33625,
          "cmd_yaw": -29.372869,
          "cmd_pitch": -30.307684
        },
        {
          "t": 5380,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 82.879,
          "real_pitch": 83.80159,
          "cmd_yaw": -28.772869,
          "cmd_pitch": -30.307684
        },
        {
          "t": 5400,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 82.30682,
          "real_pitch": 83.25487,
          "cmd_yaw": -28.172869,
          "cmd_pitch": -29.707683999999997
        },
        {
          "t": 5420,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 81.72526,
          "real_pitch": 82.69609,
          "cmd_yaw": -27.572868999999997,
          "cmd_pitch": -29.107683999999995
        },
        {
          "t": 5440,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 81.13566,
          "real_pitch": 82.12592000000001,
          "cmd_yaw": -26.972868999999996,
          "cmd_pitch": -28.507683999999994
        },
        {
          "t": 5460,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.54137,
          "real_pitch": 81.5457,
          "cmd_yaw": -26.372868999999994,
          "cmd_pitch": -27.907683999999993
        },
        {
          "t": 5480,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 79.9444,
          "real_pitch": 80.95744,
          "cmd_yaw": -25.772868999999993,
          "cmd_pitch": -27.30768399999999
        },
        {
          "t": 5500,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 79.34743,
          "real_pitch": 80.36382,
          "cmd_yaw": -25.17286899999999,
          "cmd_pitch": -26.70768399999999
        },
        {
          "t": 5520,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 78.75515,
          "real_pitch": 79.76886,
          "cmd_yaw": -24.57286899999999,
          "cmd_pitch": -26.10768399999999
        },
        {
          "t": 5540,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 78.16957000000001,
          "real_pitch": 79.17658,
          "cmd_yaw": -23.97286899999999,
          "cmd_pitch": -25.507683999999987
        },
        {
          "t": 5560,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 77.59337000000001,
          "real_pitch": 78.59033000000001,
          "cmd_yaw": -23.372868999999987,
          "cmd_pitch": -24.907683999999986
        },
        {
          "t": 5580,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 77.02789,
          "real_pitch": 78.01346000000001,
          "cmd_yaw": -22.772868999999986,
          "cmd_pitch": -24.307683999999984
        },
        {
          "t": 5600,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 76.47447,
          "real_pitch": 77.44731,
          "cmd_yaw": -22.172868999999984,
          "cmd_pitch": -23.707683999999983
        },
        {
          "t": 5620,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 75.93311,
          "real_pitch": 76.89389,
          "cmd_yaw": -21.572868999999983,
          "cmd_pitch": -23.10768399999998
        },
        {
          "t": 5640,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 75.40381000000001,
          "real_pitch": 76.3532,
          "cmd_yaw": -20.97286899999998,
          "cmd_pitch": -22.50768399999998
        },
        {
          "t": 5660,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 74.8859,
          "real_pitch": 75.82457000000001,
          "cmd_yaw": -20.37286899999998,
          "cmd_pitch": -21.90768399999998
        },
        {
          "t": 5680,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 74.38005,
          "real_pitch": 75.308,
          "cmd_yaw": -19.77286899999998,
          "cmd_pitch": -21.307683999999977
        },
        {
          "t": 5700,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 73.88492000000001,
          "real_pitch": 74.80215,
          "cmd_yaw": -19.172868999999977,
          "cmd_pitch": -20.707683999999976
        },
        {
          "t": 5720,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 73.40118,
          "real_pitch": 74.30836000000001,
          "cmd_yaw": -18.572868999999976,
          "cmd_pitch": -20.107683999999974
        },
        {
          "t": 5740,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 72.92883,
          "real_pitch": 73.82462,
          "cmd_yaw": -17.972868999999974,
          "cmd_pitch": -19.507683999999973
        },
        {
          "t": 5760,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 72.46787,
          "real_pitch": 73.35227,
          "cmd_yaw": -17.372868999999973,
          "cmd_pitch": -18.90768399999997
        },
        {
          "t": 5780,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 72.0183,
          "real_pitch": 72.89131,
          "cmd_yaw": -16.77286899999997,
          "cmd_pitch": -18.30768399999997
        },
        {
          "t": 5800,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 71.58079000000001,
          "real_pitch": 72.44107,
          "cmd_yaw": -16.17286899999997,
          "cmd_pitch": -17.70768399999997
        },
        {
          "t": 5820,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 71.15467,
          "real_pitch": 72.00356000000001,
          "cmd_yaw": -15.572868999999967,
          "cmd_pitch": -17.107683999999967
        },
        {
          "t": 5840,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 70.74128,
          "real_pitch": 71.57744,
          "cmd_yaw": -14.972868999999967,
          "cmd_pitch": -16.507683999999966
        },
        {
          "t": 5860,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 70.33995,
          "real_pitch": 71.16405,
          "cmd_yaw": -14.372868999999968,
          "cmd_pitch": -15.907683999999968
        },
        {
          "t": 5880,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 69.95068,
          "real_pitch": 70.76272,
          "cmd_yaw": -13.772868999999968,
          "cmd_pitch": -15.307683999999968
        },
        {
          "t": 5900,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 69.57347,
          "real_pitch": 70.37345,
          "cmd_yaw": -13.172868999999968,
          "cmd_pitch": -14.707683999999968
        },
        {
          "t": 5920,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 69.20832,
          "real_pitch": 69.99624,
          "cmd_yaw": -12.572868999999969,
          "cmd_pitch": -14.107683999999969
        },
        {
          "t": 5940,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 68.85523,
          "real_pitch": 69.63109,
          "cmd_yaw": -11.97286899999997,
          "cmd_pitch": -13.50768399999997
        },
        {
          "t": 5960,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 68.5142,
          "real_pitch": 69.278,
          "cmd_yaw": -11.37286899999997,
          "cmd_pitch": -12.90768399999997
        },
        {
          "t": 5980,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 68.18523,
          "real_pitch": 68.93697,
          "cmd_yaw": -10.77286899999997,
          "cmd_pitch": -12.30768399999997
        },
        {
          "t": 6000,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 67.86765,
          "real_pitch": 68.608,
          "cmd_yaw": -10.17286899999997,
          "cmd_pitch": -11.70768399999997
        },
        {
          "t": 6020,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 67.56213,
          "real_pitch": 68.29042,
          "cmd_yaw": -9.57286899999997,
          "cmd_pitch": -11.10768399999997
        },
        {
          "t": 6040,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 67.26867,
          "real_pitch": 67.9849,
          "cmd_yaw": -8.972868999999971,
          "cmd_pitch": -10.507683999999971
        },
        {
          "t": 6060,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 66.98727,
          "real_pitch": 67.69144,
          "cmd_yaw": -8.372868999999971,
          "cmd_pitch": -9.907683999999971
        },
        {
          "t": 6080,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 66.71793,
          "real_pitch": 67.41004000000001,
          "cmd_yaw": -7.772868999999972,
          "cmd_pitch": -9.307683999999972
        },
        {
          "t": 6100,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 66.46065,
          "real_pitch": 67.1407,
          "cmd_yaw": -7.172868999999972,
          "cmd_pitch": -8.707683999999972
        },
        {
          "t": 6120,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 66.21476,
          "real_pitch": 66.88342,
          "cmd_yaw": -6.572868999999972,
          "cmd_pitch": -8.107683999999972
        },
        {
          "t": 6140,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 65.9816,
          "real_pitch": 66.6382,
          "cmd_yaw": -5.972868999999973,
          "cmd_pitch": -7.507683999999973
        },
        {
          "t": 6160,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 65.76050000000001,
          "real_pitch": 66.40437,
          "cmd_yaw": -5.372868999999973,
          "cmd_pitch": -6.907683999999973
        },
        {
          "t": 6180,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 65.55079,
          "real_pitch": 66.18327000000001,
          "cmd_yaw": -4.772868999999973,
          "cmd_pitch": -6.307683999999973
        },
        {
          "t": 6200,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 65.35381,
          "real_pitch": 65.97356,
          "cmd_yaw": -4.172868999999974,
          "cmd_pitch": -5.707683999999974
        },
        {
          "t": 6220,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 65.16822,
          "real_pitch": 65.77658,
          "cmd_yaw": -3.5728689999999745,
          "cmd_pitch": -5.107683999999974
        },
        {
          "t": 6240,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 64.99469,
          "real_pitch": 65.59099,
          "cmd_yaw": -2.9728689999999744,
          "cmd_pitch": -4.5076839999999745
        },
        {
          "t": 6260,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 64.83322,
          "real_pitch": 65.41813,
          "cmd_yaw": -2.3728689999999744,
          "cmd_pitch": -3.9076839999999744
        },
        {
          "t": 6280,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 64.68381000000001,
          "real_pitch": 65.25666,
          "cmd_yaw": -1.7728689999999743,
          "cmd_pitch": -3.3076839999999743
        },
        {
          "t": 6300,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 64.54646,
          "real_pitch": 65.10725000000001,
          "cmd_yaw": -1.1728689999999742,
          "cmd_pitch": -2.7076839999999742
        },
        {
          "t": 6320,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 64.42117,
          "real_pitch": 64.9699,
          "cmd_yaw": -0.572868999999974,
          "cmd_pitch": -2.107683999999974
        },
        {
          "t": 6340,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 64.30794,
          "real_pitch": 64.84394,
          "cmd_yaw": 0.027131000000025995,
          "cmd_pitch": -1.507683999999974
        },
        {
          "t": 6360,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 64.20677,
          "real_pitch": 64.73071,
          "cmd_yaw": 0.627131000000026,
          "cmd_pitch": -0.907683999999974
        },
        {
          "t": 6380,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 64.11699,
          "real_pitch": 64.62954,
          "cmd_yaw": 1.227131000000026,
          "cmd_pitch": -0.30768399999997403
        },
        {
          "t": 6400,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 64.03994,
          "real_pitch": 64.54043,
          "cmd_yaw": 1.8271310000000258,
          "cmd_pitch": 0.29231600000002594
        },
        {
          "t": 6420,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 63.97428,
          "real_pitch": 64.46271,
          "cmd_yaw": 2.427131000000026,
          "cmd_pitch": 0.8923160000000259
        },
        {
          "t": 6440,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 63.921350000000004,
          "real_pitch": 64.39705000000001,
          "cmd_yaw": 3.027131000000026,
          "cmd_pitch": 1.492316000000026
        },
        {
          "t": 6460,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 63.87981,
          "real_pitch": 64.34412,
          "cmd_yaw": 3.627131000000026,
          "cmd_pitch": 2.092316000000026
        },
        {
          "t": 6480,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 63.85033,
          "real_pitch": 64.30258,
          "cmd_yaw": 4.227131000000027,
          "cmd_pitch": 2.692316000000026
        },
        {
          "t": 6500,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 63.832910000000005,
          "real_pitch": 64.2731,
          "cmd_yaw": 4.827131000000026,
          "cmd_pitch": 3.292316000000026
        },
        {
          "t": 6520,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 63.82755,
          "real_pitch": 64.25568,
          "cmd_yaw": 5.427131000000026,
          "cmd_pitch": 3.892316000000026
        },
        {
          "t": 6540,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 63.834250000000004,
          "real_pitch": 64.25032,
          "cmd_yaw": 6.0271310000000256,
          "cmd_pitch": 4.4923160000000255
        },
        {
          "t": 6560,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 63.853010000000005,
          "real_pitch": 64.25702,
          "cmd_yaw": 6.627131000000025,
          "cmd_pitch": 5.092316000000025
        },
        {
          "t": 6580,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 63.883160000000004,
          "real_pitch": 64.27578,
          "cmd_yaw": 7.227131000000025,
          "cmd_pitch": 5.692316000000025
        },
        {
          "t": 6600,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 63.92604,
          "real_pitch": 64.3066,
          "cmd_yaw": 7.8271310000000245,
          "cmd_pitch": 6.2923160000000244
        },
        {
          "t": 6620,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 63.98098,
          "real_pitch": 64.34881,
          "cmd_yaw": 8.427131000000024,
          "cmd_pitch": 6.892316000000024
        },
        {
          "t": 6640,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 64.04731,
          "real_pitch": 64.40375,
          "cmd_yaw": 9.027131000000024,
          "cmd_pitch": 7.492316000000024
        },
        {
          "t": 6660,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 64.12570000000001,
          "real_pitch": 64.47008,
          "cmd_yaw": 9.627131000000023,
          "cmd_pitch": 8.092316000000023
        },
        {
          "t": 6680,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 64.21682,
          "real_pitch": 64.54914000000001,
          "cmd_yaw": 10.227131000000023,
          "cmd_pitch": 8.692316000000023
        },
        {
          "t": 6700,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 64.31933000000001,
          "real_pitch": 64.63959,
          "cmd_yaw": 10.827131000000023,
          "cmd_pitch": 9.292316000000023
        },
        {
          "t": 6720,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 64.43390000000001,
          "real_pitch": 64.74210000000001,
          "cmd_yaw": 11.427131000000022,
          "cmd_pitch": 9.892316000000022
        },
        {
          "t": 6740,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 64.56053,
          "real_pitch": 64.85667000000001,
          "cmd_yaw": 12.027131000000022,
          "cmd_pitch": 10.492316000000022
        },
        {
          "t": 6760,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 64.69922,
          "real_pitch": 64.9833,
          "cmd_yaw": 12.627131000000022,
          "cmd_pitch": 11.092316000000022
        },
        {
          "t": 6780,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 64.84997,
          "real_pitch": 65.12199,
          "cmd_yaw": 13.227131000000021,
          "cmd_pitch": 11.692316000000021
        },
        {
          "t": 6800,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 65.01211,
          "real_pitch": 65.27274,
          "cmd_yaw": 13.827131000000021,
          "cmd_pitch": 12.292316000000021
        },
        {
          "t": 6820,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 65.18698,
          "real_pitch": 65.43555,
          "cmd_yaw": 14.42713100000002,
          "cmd_pitch": 12.89231600000002
        },
        {
          "t": 6840,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 65.37391000000001,
          "real_pitch": 65.60975,
          "cmd_yaw": 15.02713100000002,
          "cmd_pitch": 13.49231600000002
        },
        {
          "t": 6860,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 65.57223,
          "real_pitch": 65.79668000000001,
          "cmd_yaw": 15.62713100000002,
          "cmd_pitch": 14.09231600000002
        },
        {
          "t": 6880,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 65.78261,
          "real_pitch": 65.995,
          "cmd_yaw": 16.227131000000018,
          "cmd_pitch": 14.69231600000002
        },
        {
          "t": 6900,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 66.00572,
          "real_pitch": 66.20605,
          "cmd_yaw": 16.82713100000002,
          "cmd_pitch": 15.29231600000002
        },
        {
          "t": 6920,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 66.24022000000001,
          "real_pitch": 66.42849,
          "cmd_yaw": 17.42713100000002,
          "cmd_pitch": 15.89231600000002
        },
        {
          "t": 6940,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 66.48678,
          "real_pitch": 66.66299000000001,
          "cmd_yaw": 18.027131000000022,
          "cmd_pitch": 16.492316000000024
        },
        {
          "t": 6960,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 66.7454,
          "real_pitch": 66.90955,
          "cmd_yaw": 18.627131000000023,
          "cmd_pitch": 17.092316000000025
        },
        {
          "t": 6980,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 67.01608,
          "real_pitch": 67.16817,
          "cmd_yaw": 19.227131000000025,
          "cmd_pitch": 17.692316000000027
        },
        {
          "t": 7000,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 67.29882,
          "real_pitch": 67.43885,
          "cmd_yaw": 19.827131000000026,
          "cmd_pitch": 18.292316000000028
        },
        {
          "t": 7020,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 67.59295,
          "real_pitch": 67.72159,
          "cmd_yaw": 20.427131000000028,
          "cmd_pitch": 18.89231600000003
        },
        {
          "t": 7040,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 67.89981,
          "real_pitch": 68.01639,
          "cmd_yaw": 21.02713100000003,
          "cmd_pitch": 19.49231600000003
        },
        {
          "t": 7060,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 68.21873000000001,
          "real_pitch": 68.32258,
          "cmd_yaw": 21.62713100000003,
          "cmd_pitch": 20.092316000000032
        },
        {
          "t": 7080,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 68.54904,
          "real_pitch": 68.64150000000001,
          "cmd_yaw": 22.227131000000032,
          "cmd_pitch": 20.692316000000034
        },
        {
          "t": 7100,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 68.89141000000001,
          "real_pitch": 68.97181,
          "cmd_yaw": 22.827131000000033,
          "cmd_pitch": 21.292316000000035
        },
        {
          "t": 7120,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 69.24651,
          "real_pitch": 69.31485,
          "cmd_yaw": 23.427131000000035,
          "cmd_pitch": 21.892316000000037
        },
        {
          "t": 7140,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 69.613,
          "real_pitch": 69.66928,
          "cmd_yaw": 24.027131000000036,
          "cmd_pitch": 22.492316000000038
        },
        {
          "t": 7160,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 69.99155,
          "real_pitch": 70.03577,
          "cmd_yaw": 24.627131000000038,
          "cmd_pitch": 23.09231600000004
        },
        {
          "t": 7180,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 70.38216,
          "real_pitch": 70.41432,
          "cmd_yaw": 25.22713100000004,
          "cmd_pitch": 23.69231600000004
        },
        {
          "t": 7200,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 70.78483,
          "real_pitch": 70.80493,
          "cmd_yaw": 25.82713100000004,
          "cmd_pitch": 24.292316000000042
        },
        {
          "t": 7220,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 71.19956,
          "real_pitch": 71.2076,
          "cmd_yaw": 26.427131000000042,
          "cmd_pitch": 24.892316000000044
        },
        {
          "t": 7240,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 71.62635,
          "real_pitch": 71.62233,
          "cmd_yaw": 27.027131000000043,
          "cmd_pitch": 25.492316000000045
        },
        {
          "t": 7260,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 72.06453,
          "real_pitch": 72.04912,
          "cmd_yaw": 27.627131000000045,
          "cmd_pitch": 26.092316000000046
        },
        {
          "t": 7280,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 72.51544,
          "real_pitch": 72.4873,
          "cmd_yaw": 28.227131000000046,
          "cmd_pitch": 26.692316000000048
        },
        {
          "t": 7300,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 72.97774,
          "real_pitch": 72.93821,
          "cmd_yaw": 28.827131000000048,
          "cmd_pitch": 27.29231600000005
        },
        {
          "t": 7320,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 73.45277,
          "real_pitch": 73.40051,
          "cmd_yaw": 29.42713100000005,
          "cmd_pitch": 27.89231600000005
        },
        {
          "t": 7340,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 73.93919,
          "real_pitch": 73.87554,
          "cmd_yaw": 30.02713100000005,
          "cmd_pitch": 28.492316000000052
        },
        {
          "t": 7360,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 74.43767,
          "real_pitch": 74.36196,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.092316000000054
        },
        {
          "t": 7380,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 74.94821,
          "real_pitch": 74.86044,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 7400,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 75.47081,
          "real_pitch": 75.37165,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 7420,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 76.00547,
          "real_pitch": 75.89425,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 7440,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 76.55219,
          "real_pitch": 76.42891,
          "cmd_yaw": 30.627131,
          "cmd_pitch": 29.692316
        },
        {
          "t": 7460,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 77.11097000000001,
          "real_pitch": 76.97496,
          "cmd_yaw": 30.027130999999997,
          "cmd_pitch": 29.092316
        },
        {
          "t": 7480,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 77.68114,
          "real_pitch": 77.53374000000001,
          "cmd_yaw": 29.427130999999996,
          "cmd_pitch": 28.492316
        },
        {
          "t": 7500,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 78.26136,
          "real_pitch": 78.10391,
          "cmd_yaw": 28.827130999999994,
          "cmd_pitch": 27.892315999999997
        },
        {
          "t": 7520,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 78.84962,
          "real_pitch": 78.68413,
          "cmd_yaw": 28.227130999999993,
          "cmd_pitch": 27.292315999999996
        },
        {
          "t": 7540,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 79.44324,
          "real_pitch": 79.27239,
          "cmd_yaw": 27.62713099999999,
          "cmd_pitch": 26.692315999999995
        },
        {
          "t": 7560,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.04021,
          "real_pitch": 79.86601,
          "cmd_yaw": 27.02713099999999,
          "cmd_pitch": 26.092315999999993
        },
        {
          "t": 7580,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 80.63651,
          "real_pitch": 80.46097,
          "cmd_yaw": 26.42713099999999,
          "cmd_pitch": 25.49231599999999
        },
        {
          "t": 7600,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 81.22946,
          "real_pitch": 81.05325,
          "cmd_yaw": 25.827130999999987,
          "cmd_pitch": 24.89231599999999
        },
        {
          "t": 7620,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 81.81504,
          "real_pitch": 81.6395,
          "cmd_yaw": 25.227130999999986,
          "cmd_pitch": 24.29231599999999
        },
        {
          "t": 7640,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 82.39191,
          "real_pitch": 82.21704,
          "cmd_yaw": 24.627130999999984,
          "cmd_pitch": 23.692315999999987
        },
        {
          "t": 7660,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 82.95739,
          "real_pitch": 82.78252,
          "cmd_yaw": 24.027130999999983,
          "cmd_pitch": 23.092315999999986
        },
        {
          "t": 7680,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 83.51081,
          "real_pitch": 83.33661000000001,
          "cmd_yaw": 23.42713099999998,
          "cmd_pitch": 22.492315999999985
        },
        {
          "t": 7700,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 84.0515,
          "real_pitch": 83.8773,
          "cmd_yaw": 22.82713099999998,
          "cmd_pitch": 21.892315999999983
        },
        {
          "t": 7720,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 84.5808,
          "real_pitch": 84.40593,
          "cmd_yaw": 22.22713099999998,
          "cmd_pitch": 21.292315999999982
        },
        {
          "t": 7740,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 85.09804,
          "real_pitch": 84.9225,
          "cmd_yaw": 21.627130999999977,
          "cmd_pitch": 20.69231599999998
        },
        {
          "t": 7760,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 85.60389,
          "real_pitch": 85.42768000000001,
          "cmd_yaw": 21.027130999999976,
          "cmd_pitch": 20.09231599999998
        },
        {
          "t": 7780,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 86.09902,
          "real_pitch": 85.92214,
          "cmd_yaw": 20.427130999999974,
          "cmd_pitch": 19.492315999999978
        },
        {
          "t": 7800,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 86.58276000000001,
          "real_pitch": 86.40521,
          "cmd_yaw": 19.827130999999973,
          "cmd_pitch": 18.892315999999976
        },
        {
          "t": 7820,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 87.05511,
          "real_pitch": 86.87756,
          "cmd_yaw": 19.22713099999997,
          "cmd_pitch": 18.292315999999975
        },
        {
          "t": 7840,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 87.51674,
          "real_pitch": 87.33919,
          "cmd_yaw": 18.62713099999997,
          "cmd_pitch": 17.692315999999973
        },
        {
          "t": 7860,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 87.96631000000001,
          "real_pitch": 87.78876,
          "cmd_yaw": 18.02713099999997,
          "cmd_pitch": 17.092315999999972
        },
        {
          "t": 7880,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 88.40382,
          "real_pitch": 88.22694,
          "cmd_yaw": 17.427130999999967,
          "cmd_pitch": 16.49231599999997
        },
        {
          "t": 7900,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 88.82927000000001,
          "real_pitch": 88.65239,
          "cmd_yaw": 16.827130999999966,
          "cmd_pitch": 15.892315999999967
        },
        {
          "t": 7920,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 89.24266,
          "real_pitch": 89.06578,
          "cmd_yaw": 16.227130999999968,
          "cmd_pitch": 15.292315999999968
        },
        {
          "t": 7940,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 89.64399,
          "real_pitch": 89.46778,
          "cmd_yaw": 15.627130999999968,
          "cmd_pitch": 14.692315999999968
        },
        {
          "t": 7960,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 90.03326,
          "real_pitch": 89.85638,
          "cmd_yaw": 15.027130999999969,
          "cmd_pitch": 14.092315999999968
        },
        {
          "t": 7980,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 90.41047,
          "real_pitch": 90.23359,
          "cmd_yaw": 14.427130999999969,
          "cmd_pitch": 13.492315999999969
        },
        {
          "t": 8000,
          "expected_yaw": 80,
          "expected_pitch": 80,
          "real_yaw": 90.77562,
          "real_pitch": 90.59874,
          "cmd_yaw": 13.82713099999997,
          "cmd_pitch": 12.892315999999969
        }
      ]
    }
  ]
};

#include "main/movie/movie.h"
#include "Dolphin/PPCArch.h"
#include <string.h>
#include "main/graphics/graphic.h"

#ifdef __MWERKS__
#define FLUSH_CACHE_LINE(line) asm { dcbf 0, line }
#else
#define FLUSH_CACHE_LINE(line) DCFlushRange(line, 32);
#endif

u16 movieVolumeCurve[0x80] = {
    0, 2, 8, 18, 32, 50, 73, 99, 130, 164, 203, 245,
    292, 343, 398, 457, 520, 587, 658, 733, 812, 895, 983, 1074,
    1170, 1269, 1373, 1481, 1592, 1708, 1828, 1952, 2080, 2212, 2348, 2488,
    2632, 2781, 2933, 3090, 3250, 3415, 3583, 3756, 3933, 4114, 4298, 4487,
    4680, 4877, 5079, 5284, 5493, 5706, 5924, 6145, 6371, 6600, 6834, 7072,
    7313, 7559, 7809, 8063, 8321, 8583, 8849, 9119, 9394, 9672, 9954, 10241,
    10531, 10826, 11125, 11427, 11734, 12045, 12360, 12679, 13002, 13329, 13660, 13995,
    14335, 14678, 15025, 15377, 15732, 16092, 16456, 16823, 17195, 17571, 17951, 18335,
    18723, 19115, 19511, 19911, 20316, 20724, 21136, 21553, 21974, 22398, 22827, 23260,
    23696, 24137, 24582, 25031, 25484, 25941, 26402, 26868, 27337, 27810, 28288, 28769,
    29255, 29744, 30238, 30736, 31238, 31744, 32254, 32768,
};

#define CLAMP_FOUR(v) v, v, v, v
#define CLAMP_16(v) CLAMP_FOUR(v), CLAMP_FOUR(v), CLAMP_FOUR(v), CLAMP_FOUR(v)
#define CLAMP_64(v) CLAMP_16(v), CLAMP_16(v), CLAMP_16(v), CLAMP_16(v)

MovieColorTable yuvToRgbTable = {
    {
        182, 186, 191, 195, 200, 205, 209, 214, 219, 223, 228, 233, 237, 242,
        247, 251, 256, 261, 265, 270, 275, 279, 284, 289, 293, 298, 303, 307,
        312, 317, 321, 326, 330, 335, 340, 344, 349, 354, 358, 363, 368, 372,
        377, 382, 386, 391, 396, 400, 405, 410, 414, 419, 424, 428, 433, 438,
        442, 447, 452, 456, 461, 466, 470, 475, 479, 484, 489, 493, 498, 503,
        507, 512, 517, 521, 526, 531, 535, 540, 545, 549, 554, 559, 563, 568,
        573, 577, 582, 587, 591, 596, 601, 605, 610, 615, 619, 624, 628, 633,
        638, 642, 647, 652, 656, 661, 666, 670, 675, 680, 684, 689, 694, 698,
        703, 708, 712, 717, 722, 726, 731, 736, 740, 745, 750, 754, 759, 764,
        768, 773, 777, 782, 787, 791, 796, 801, 805, 810, 815, 819, 824, 829,
        833, 838, 843, 847, 852, 857, 861, 866, 871, 875, 880, 885, 889, 894,
        899, 903, 908, 912, 917, 922, 926, 931, 936, 940, 945, 950, 954, 959,
        964, 968, 973, 978, 982, 987, 992, 996, 1001, 1006, 1010, 1015, 1020, 1024,
        1029, 1034, 1038, 1043, 1048, 1052, 1057, 1061, 1066, 1071, 1075, 1080, 1085, 1089,
        1094, 1099, 1103, 1108, 1113, 1117, 1122, 1127, 1131, 1136, 1141, 1145, 1150, 1155,
        1159, 1164, 1169, 1173, 1178, 1183, 1187, 1192, 1197, 1201, 1206, 1210, 1215, 1220,
        1224, 1229, 1234, 1238, 1243, 1248, 1252, 1257, 1262, 1266, 1271, 1276, 1280, 1285,
        1290, 1294, 1299, 1304, 1308, 1313, 1318, 1322, 1327, 1332, 1336, 1341, 1346, 1350,
        1355, 1359, 1364, 1369,
    },
    {
        -817, -811, -804, -798, -792, -785, -779, -772, -766, -760, -753, -747, -741, -734,
        -728, -721, -715, -709, -702, -696, -689, -683, -677, -670, -664, -658, -651, -645,
        -638, -632, -626, -619, -613, -606, -600, -594, -587, -581, -575, -568, -562, -555,
        -549, -543, -536, -530, -523, -517, -511, -504, -498, -492, -485, -479, -472, -466,
        -460, -453, -447, -440, -434, -428, -421, -415, -409, -402, -396, -389, -383, -377,
        -370, -364, -358, -351, -345, -338, -332, -326, -319, -313, -306, -300, -294, -287,
        -281, -275, -268, -262, -255, -249, -243, -236, -230, -223, -217, -211, -204, -198,
        -192, -185, -179, -172, -166, -160, -153, -147, -140, -134, -128, -121, -115, -109,
        -102, -96, -89, -83, -77, -70, -64, -57, -51, -45, -38, -32, -26, -19,
        -13, -6, 0, 6, 13, 19, 26, 32, 38, 45, 51, 57, 64, 70,
        77, 83, 89, 96, 102, 109, 115, 121, 128, 134, 140, 147, 153, 160,
        166, 172, 179, 185, 192, 198, 204, 211, 217, 223, 230, 236, 243, 249,
        255, 262, 268, 275, 281, 287, 294, 300, 306, 313, 319, 326, 332, 338,
        345, 351, 358, 364, 370, 377, 383, 389, 396, 402, 409, 415, 421, 428,
        434, 440, 447, 453, 460, 466, 472, 479, 485, 492, 498, 504, 511, 517,
        523, 530, 536, 543, 549, 555, 562, 568, 575, 581, 587, 594, 600, 606,
        613, 619, 626, 632, 638, 645, 651, 658, 664, 670, 677, 683, 689, 696,
        702, 709, 715, 721, 728, 734, 741, 747, 753, 760, 766, 772, 779, 785,
        792, 798, 804, 811,
    },
    {
        416, 413, 410, 407, 403, 400, 397, 393, 390, 387, 384, 380, 377, 374,
        371, 367, 364, 361, 358, 354, 351, 348, 345, 341, 338, 335, 332, 328,
        325, 322, 319, 315, 312, 309, 306, 302, 299, 296, 293, 289, 286, 283,
        280, 276, 273, 270, 267, 263, 260, 257, 254, 250, 247, 244, 241, 237,
        234, 231, 228, 224, 221, 218, 215, 211, 208, 205, 202, 198, 195, 192,
        189, 185, 182, 179, 176, 172, 169, 166, 163, 159, 156, 153, 150, 146,
        143, 140, 137, 133, 130, 127, 124, 120, 117, 114, 111, 107, 104, 101,
        98, 94, 91, 88, 85, 81, 78, 75, 72, 68, 65, 62, 59, 55,
        52, 49, 46, 42, 39, 36, 33, 29, 26, 23, 20, 16, 13, 10,
        7, 3, 0, -3, -7, -10, -13, -16, -20, -23, -26, -29, -33, -36,
        -39, -42, -46, -49, -52, -55, -59, -62, -65, -68, -72, -75, -78, -81,
        -85, -88, -91, -94, -98, -101, -104, -107, -111, -114, -117, -120, -124, -127,
        -130, -133, -137, -140, -143, -146, -150, -153, -156, -159, -163, -166, -169, -172,
        -176, -179, -182, -185, -189, -192, -195, -198, -202, -205, -208, -211, -215, -218,
        -221, -224, -228, -231, -234, -237, -241, -244, -247, -250, -254, -257, -260, -263,
        -267, -270, -273, -276, -280, -283, -286, -289, -293, -296, -299, -302, -306, -309,
        -312, -315, -319, -322, -325, -328, -332, -335, -338, -341, -345, -348, -351, -354,
        -358, -361, -364, -367, -371, -374, -377, -380, -384, -387, -390, -393, -397, -400,
        -403, -407, -410, -413,
    },
    {
        200, 199, 197, 196, 194, 192, 191, 189, 188, 186, 185, 183, 181, 180,
        178, 177, 175, 174, 172, 170, 169, 167, 166, 164, 163, 161, 160, 158,
        156, 155, 153, 152, 150, 149, 147, 145, 144, 142, 141, 139, 138, 136,
        135, 133, 131, 130, 128, 127, 125, 124, 122, 120, 119, 117, 116, 114,
        113, 111, 109, 108, 106, 105, 103, 102, 100, 99, 97, 95, 94, 92,
        91, 89, 88, 86, 84, 83, 81, 80, 78, 77, 75, 74, 72, 70,
        69, 67, 66, 64, 63, 61, 59, 58, 56, 55, 53, 52, 50, 48,
        47, 45, 44, 42, 41, 39, 38, 36, 34, 33, 31, 30, 28, 27,
        25, 23, 22, 20, 19, 17, 16, 14, 13, 11, 9, 8, 6, 5,
        3, 2, 0, -2, -3, -5, -6, -8, -9, -11, -13, -14, -16, -17,
        -19, -20, -22, -23, -25, -27, -28, -30, -31, -33, -34, -36, -38, -39,
        -41, -42, -44, -45, -47, -48, -50, -52, -53, -55, -56, -58, -59, -61,
        -63, -64, -66, -67, -69, -70, -72, -74, -75, -77, -78, -80, -81, -83,
        -84, -86, -88, -89, -91, -92, -94, -95, -97, -99, -100, -102, -103, -105,
        -106, -108, -109, -111, -113, -114, -116, -117, -119, -120, -122, -124, -125, -127,
        -128, -130, -131, -133, -135, -136, -138, -139, -141, -142, -144, -145, -147, -149,
        -150, -152, -153, -155, -156, -158, -160, -161, -163, -164, -166, -167, -169, -170,
        -172, -174, -175, -177, -178, -180, -181, -183, -185, -186, -188, -189, -191, -192,
        -194, -196, -197, -199,
    },
    {
        -1033, -1025, -1017, -1009, -1001, -993, -985, -977, -969, -961, -952, -944, -936, -928,
        -920, -912, -904, -896, -888, -880, -872, -864, -856, -848, -839, -831, -823, -815,
        -807, -799, -791, -783, -775, -767, -759, -751, -743, -735, -726, -718, -710, -702,
        -694, -686, -678, -670, -662, -654, -646, -638, -630, -622, -613, -605, -597, -589,
        -581, -573, -565, -557, -549, -541, -533, -525, -517, -509, -500, -492, -484, -476,
        -468, -460, -452, -444, -436, -428, -420, -412, -404, -396, -387, -379, -371, -363,
        -355, -347, -339, -331, -323, -315, -307, -299, -291, -283, -274, -266, -258, -250,
        -242, -234, -226, -218, -210, -202, -194, -186, -178, -170, -161, -153, -145, -137,
        -129, -121, -113, -105, -97, -89, -81, -73, -65, -57, -48, -40, -32, -24,
        -16, -8, 0, 8, 16, 24, 32, 40, 48, 57, 65, 73, 81, 89,
        97, 105, 113, 121, 129, 137, 145, 153, 161, 170, 178, 186, 194, 202,
        210, 218, 226, 234, 242, 250, 258, 266, 274, 283, 291, 299, 307, 315,
        323, 331, 339, 347, 355, 363, 371, 379, 387, 396, 404, 412, 420, 428,
        436, 444, 452, 460, 468, 476, 484, 492, 500, 509, 517, 525, 533, 541,
        549, 557, 565, 573, 581, 589, 597, 605, 613, 622, 630, 638, 646, 654,
        662, 670, 678, 686, 694, 702, 710, 718, 726, 735, 743, 751, 759, 767,
        775, 783, 791, 799, 807, 815, 823, 831, 839, 848, 856, 864, 872, 880,
        888, 896, 904, 912, 920, 928, 936, 944, 952, 961, 969, 977, 985, 993,
        1001, 1009, 1017, 1025,
    },
    {
        CLAMP_64(0), CLAMP_64(0), CLAMP_64(0), CLAMP_64(0), 0, 0,
        CLAMP_FOUR(1), CLAMP_FOUR(2), CLAMP_FOUR(3), CLAMP_FOUR(4), CLAMP_FOUR(5),
        CLAMP_FOUR(6), CLAMP_FOUR(7), CLAMP_FOUR(8), CLAMP_FOUR(9), CLAMP_FOUR(10),
        CLAMP_FOUR(11), CLAMP_FOUR(12), CLAMP_FOUR(13), CLAMP_FOUR(14), CLAMP_FOUR(15),
        CLAMP_FOUR(16), CLAMP_FOUR(17), CLAMP_FOUR(18), CLAMP_FOUR(19), CLAMP_FOUR(20),
        CLAMP_FOUR(21), CLAMP_FOUR(22), CLAMP_FOUR(23), CLAMP_FOUR(24), CLAMP_FOUR(25),
        CLAMP_FOUR(26), CLAMP_FOUR(27), CLAMP_FOUR(28), CLAMP_FOUR(29), CLAMP_FOUR(30),
        CLAMP_FOUR(31), CLAMP_FOUR(32), CLAMP_FOUR(33), CLAMP_FOUR(34), CLAMP_FOUR(35),
        CLAMP_FOUR(36), CLAMP_FOUR(37), CLAMP_FOUR(38), CLAMP_FOUR(39), CLAMP_FOUR(40),
        CLAMP_FOUR(41), CLAMP_FOUR(42), CLAMP_FOUR(43), CLAMP_FOUR(44), CLAMP_FOUR(45),
        CLAMP_FOUR(46), CLAMP_FOUR(47), CLAMP_FOUR(48), CLAMP_FOUR(49), CLAMP_FOUR(50),
        CLAMP_FOUR(51), CLAMP_FOUR(52), CLAMP_FOUR(53), CLAMP_FOUR(54), CLAMP_FOUR(55),
        CLAMP_FOUR(56), CLAMP_FOUR(57), CLAMP_FOUR(58), CLAMP_FOUR(59), CLAMP_FOUR(60),
        CLAMP_FOUR(61), CLAMP_FOUR(62), CLAMP_FOUR(63), CLAMP_FOUR(64), CLAMP_FOUR(65),
        CLAMP_FOUR(66), CLAMP_FOUR(67), CLAMP_FOUR(68), CLAMP_FOUR(69), CLAMP_FOUR(70),
        CLAMP_FOUR(71), CLAMP_FOUR(72), CLAMP_FOUR(73), CLAMP_FOUR(74), CLAMP_FOUR(75),
        CLAMP_FOUR(76), CLAMP_FOUR(77), CLAMP_FOUR(78), CLAMP_FOUR(79), CLAMP_FOUR(80),
        CLAMP_FOUR(81), CLAMP_FOUR(82), CLAMP_FOUR(83), CLAMP_FOUR(84), CLAMP_FOUR(85),
        CLAMP_FOUR(86), CLAMP_FOUR(87), CLAMP_FOUR(88), CLAMP_FOUR(89), CLAMP_FOUR(90),
        CLAMP_FOUR(91), CLAMP_FOUR(92), CLAMP_FOUR(93), CLAMP_FOUR(94), CLAMP_FOUR(95),
        CLAMP_FOUR(96), CLAMP_FOUR(97), CLAMP_FOUR(98), CLAMP_FOUR(99), CLAMP_FOUR(100),
        CLAMP_FOUR(101), CLAMP_FOUR(102), CLAMP_FOUR(103), CLAMP_FOUR(104), CLAMP_FOUR(105),
        CLAMP_FOUR(106), CLAMP_FOUR(107), CLAMP_FOUR(108), CLAMP_FOUR(109), CLAMP_FOUR(110),
        CLAMP_FOUR(111), CLAMP_FOUR(112), CLAMP_FOUR(113), CLAMP_FOUR(114), CLAMP_FOUR(115),
        CLAMP_FOUR(116), CLAMP_FOUR(117), CLAMP_FOUR(118), CLAMP_FOUR(119), CLAMP_FOUR(120),
        CLAMP_FOUR(121), CLAMP_FOUR(122), CLAMP_FOUR(123), CLAMP_FOUR(124), CLAMP_FOUR(125),
        CLAMP_FOUR(126), CLAMP_FOUR(127), CLAMP_FOUR(128), CLAMP_FOUR(129), CLAMP_FOUR(130),
        CLAMP_FOUR(131), CLAMP_FOUR(132), CLAMP_FOUR(133), CLAMP_FOUR(134), CLAMP_FOUR(135),
        CLAMP_FOUR(136), CLAMP_FOUR(137), CLAMP_FOUR(138), CLAMP_FOUR(139), CLAMP_FOUR(140),
        CLAMP_FOUR(141), CLAMP_FOUR(142), CLAMP_FOUR(143), CLAMP_FOUR(144), CLAMP_FOUR(145),
        CLAMP_FOUR(146), CLAMP_FOUR(147), CLAMP_FOUR(148), CLAMP_FOUR(149), CLAMP_FOUR(150),
        CLAMP_FOUR(151), CLAMP_FOUR(152), CLAMP_FOUR(153), CLAMP_FOUR(154), CLAMP_FOUR(155),
        CLAMP_FOUR(156), CLAMP_FOUR(157), CLAMP_FOUR(158), CLAMP_FOUR(159), CLAMP_FOUR(160),
        CLAMP_FOUR(161), CLAMP_FOUR(162), CLAMP_FOUR(163), CLAMP_FOUR(164), CLAMP_FOUR(165),
        CLAMP_FOUR(166), CLAMP_FOUR(167), CLAMP_FOUR(168), CLAMP_FOUR(169), CLAMP_FOUR(170),
        CLAMP_FOUR(171), CLAMP_FOUR(172), CLAMP_FOUR(173), CLAMP_FOUR(174), CLAMP_FOUR(175),
        CLAMP_FOUR(176), CLAMP_FOUR(177), CLAMP_FOUR(178), CLAMP_FOUR(179), CLAMP_FOUR(180),
        CLAMP_FOUR(181), CLAMP_FOUR(182), CLAMP_FOUR(183), CLAMP_FOUR(184), CLAMP_FOUR(185),
        CLAMP_FOUR(186), CLAMP_FOUR(187), CLAMP_FOUR(188), CLAMP_FOUR(189), CLAMP_FOUR(190),
        CLAMP_FOUR(191), CLAMP_FOUR(192), CLAMP_FOUR(193), CLAMP_FOUR(194), CLAMP_FOUR(195),
        CLAMP_FOUR(196), CLAMP_FOUR(197), CLAMP_FOUR(198), CLAMP_FOUR(199), CLAMP_FOUR(200),
        CLAMP_FOUR(201), CLAMP_FOUR(202), CLAMP_FOUR(203), CLAMP_FOUR(204), CLAMP_FOUR(205),
        CLAMP_FOUR(206), CLAMP_FOUR(207), CLAMP_FOUR(208), CLAMP_FOUR(209), CLAMP_FOUR(210),
        CLAMP_FOUR(211), CLAMP_FOUR(212), CLAMP_FOUR(213), CLAMP_FOUR(214), CLAMP_FOUR(215),
        CLAMP_FOUR(216), CLAMP_FOUR(217), CLAMP_FOUR(218), CLAMP_FOUR(219), CLAMP_FOUR(220),
        CLAMP_FOUR(221), CLAMP_FOUR(222), CLAMP_FOUR(223), CLAMP_FOUR(224), CLAMP_FOUR(225),
        CLAMP_FOUR(226), CLAMP_FOUR(227), CLAMP_FOUR(228), CLAMP_FOUR(229), CLAMP_FOUR(230),
        CLAMP_FOUR(231), CLAMP_FOUR(232), CLAMP_FOUR(233), CLAMP_FOUR(234), CLAMP_FOUR(235),
        CLAMP_FOUR(236), CLAMP_FOUR(237), CLAMP_FOUR(238), CLAMP_FOUR(239), CLAMP_FOUR(240),
        CLAMP_FOUR(241), CLAMP_FOUR(242), CLAMP_FOUR(243), CLAMP_FOUR(244), CLAMP_FOUR(245),
        CLAMP_FOUR(246), CLAMP_FOUR(247), CLAMP_FOUR(248), CLAMP_FOUR(249), CLAMP_FOUR(250),
        CLAMP_FOUR(251), CLAMP_FOUR(252), CLAMP_FOUR(253), CLAMP_FOUR(254),
        CLAMP_64(255), CLAMP_64(255), CLAMP_64(255), CLAMP_64(255), 255, 255, 255, 255, 255, 255,
    },
};

#undef CLAMP_64
#undef CLAMP_16
#undef CLAMP_FOUR

/* A GX display list must be 32-byte aligned, which aligns the whole .data section. */
u8 movieQuadDisplayList[32] ATTRIBUTE_ALIGN(32) = {
    GX_QUADS, 0, 4,
    0, 0, 0,
    1, 1, 0,
    2, 1, 1,
    3, 0, 1,
};

DrawCallbackNode movieDrawCallbacks[2] = {
    { 0, movie_draw },
    { 0, movie_draw },
};

#define ALIGN32(x) (((x) + 31) & ~31)
#define AUDIO_RING_FACTOR 28 // the mixed audio ring holds this many times the packet buffer
#define MOVIE_HEADER_SIZE 0x44
#define MOVIE_SLOTS 6
#define AUDIO_MODE_NONE 0xFF
#define AUDIO_MODE_32KHZ 0 // the AI DSP sample rate value for 32 kHz audio
#define AUDIO_MODE_48KHZ 1 // the AI DSP sample rate value for 48 kHz audio
#define MOVIE_SAMPLE_RATE_32KHZ 32028 // the sample rate in the movie file
#define MOVIE_SAMPLE_RATE_48KHZ 48042
#define MOVIE_SCREEN_WIDTH 640 // the 640x480 frame the movie is centred in
#define MOVIE_SCREEN_HEIGHT 480
#define AUDIO_DMA_SAMPLES_48KHZ 240 // one audio DMA at 48 kHz: 240 samples (5 ms) of 4 bytes each
#define AUDIO_DMA_BYTES_48KHZ 960
#define AUDIO_DMA_SAMPLES_32KHZ 160 // one audio DMA at 32 kHz: 160 samples (5 ms)
#define AUDIO_DMA_BYTES_32KHZ 640
/* movieDecodeStep: the step movie_decodePacket runs next. */
enum {
    MOVIE_DECODE_STEP_NEXT_BLOCK = 0,
    MOVIE_DECODE_STEP_PACKET_HEADER = 1,
    MOVIE_DECODE_STEP_PACKET_DATA = 2,
};

static inline void pauseMovie(MovieDecoder* movie) {
    if (movie->flags & MOVIE_PLAYING) {
        movie->flags = MOVIE_PAUSED;
        movie->pauseTime = OSGetTime();
    }
}

static inline void resumeMovie(MovieDecoder* movie, u8 mode) {
    if (movie == NULL) {
        return;
    }
    if (movie->flags == 0 || movie->flags == MOVIE_STOPPED) {
        movie->mode = mode;
        OSSendMessage(&movieMessageQueue, (OSMessage)MOVIE_MSG_PLAY, OS_MESSAGE_NOBLOCK);
    } else if (movie->flags & MOVIE_PAUSED) {
        movie->flags = MOVIE_PLAYING;
        movie->clockStart += OSGetTime() - movie->pauseTime;
    }
}

GXTexObj movieTexObj;
static u8 movieDecodeStack[0x2000];
static u8 movieControlStack[0x1000] ATTRIBUTE_ALIGN(32);
LATE_STATIC OSMessageQueue movieMessageQueue;
static OSMessage movieMessageBuffer[8];
static OSThread movieControlThreadObj;
LATE_STATIC OSThread movieDecodeThreadObj;
LATE_STATIC Mtx44 movieProjectionMtx;
LATE_STATIC u8 movieAudioDmaBuffers[2][0xF00] ATTRIBUTE_ALIGN(32);
static s16 movieQuadVerts0[12] ATTRIBUTE_ALIGN(32);
LATE_STATIC s16 movieQuadVerts1[12] ATTRIBUTE_ALIGN(32);

static inline void mixAudio(s16* out) {
    u8 volume = movieAudioVolume;
    u8 flags;
    MovieDecoder* movie = currentMovie;
    u32 size = movieAudioDmaBytes;
    s16 sample;
    u32 i;
    u8* src;
    s16* dst;
    u32 offset;

    if (movie != NULL && ((flags = movie->flags) & MOVIE_PLAYING) && !(flags & MOVIE_BUFFERING) && (movie->mode & MOVIE_MODE_AUDIO)) {
        src = movie->audioRead;
        if (src >= movie->audioWrite || (src + size <= movie->audioWrite && !(flags & MOVIE_PAUSED))) {
            dst = out;
            offset = 0;
            for (i = 0; i < size / 2; i++) {
                if (src + offset > movie->audioEnd) {
                    src = movie->audioStart - offset;
                }
                sample = *(s16*)(src + offset);
                offset += 2;
                *dst += (s16)((sample & 0x8000) + (((sample * movieVolumeCurve[volume & 0x7F]) >> 15) & 0x7FFF));
                dst++;
            }
            movie->audioRead += size;
            movie->audioPosition += size;
            movie->clockStart = OSGetTime();
            if (movie->audioRead >= movie->audioEnd) {
                movie->audioRead = movie->audioStart + (movie->audioRead - movie->audioEnd);
            }
        }
    }
}

static inline void resetMoviePosition(MovieDecoder* movie) {
    movie->audioPosition = 0;
    movie->clockStart = 0;
    movie->timedFrames = 0;
    movie->decodeMicros = 0;
    movie->audioPackets = 0;
    movie->videoPackets = 0;
    movie->framePosition = 0;
    movie->blockIndex = 0;
    movie->audioRead = movie->audioWrite = movie->audioStart;
}

static inline BOOL startMovieBlock(MovieDecoder* movie, BOOL rewind) {
    BOOL enabled;

    if (rewind && !movie_read(movie, MOVIE_HEADER_SIZE)) {
        return FALSE;
    }
    if (!movie_read(&movie->blockHeader, sizeof(movie->blockHeader))) {
        OSPanic("movie.c", DEMO_VALUE(0x347, 0x355), "sNp_MovDecodeThread()::ERR!! broken file.\n");
        return FALSE;
    }
    if ((movie->mode & MOVIE_MODE_AUDIO) && movie->audioMode == AUDIO_MODE_NONE) {
        movie->mode &= ~MOVIE_MODE_AUDIO;
    }
    enabled = OSDisableInterrupts();
    resetMoviePosition(movie);
    movie->flags = MOVIE_PLAYING | MOVIE_BUFFERING;
    movieDecodeStep = MOVIE_DECODE_STEP_NEXT_BLOCK;
    OSRestoreInterrupts(enabled);
    return TRUE;
}

static inline void updateMovieClock(MovieDecoder* movie) {
    if (movie->mode & MOVIE_MODE_AUDIO) {
        movie->currentFrame = (movie->audioPosition * 1000000 / (movie->sampleRate * 4) +
                               OSTicksToMicroseconds(OSGetTime() - movie->clockStart)) / movie->frameInterval;
    } else {
        movie->currentFrame = OSTicksToMicroseconds(OSGetTime() - movie->clockStart) / movie->frameInterval;
    }
}

static inline u32 moviePlaybackFrame(MovieDecoder* movie) {
    u32 frame;

    if (movie->mode & MOVIE_MODE_AUDIO) {
        frame = movie->audioPosition ?
            movie->audioPosition * 1000000 / (movie->sampleRate * 4) / movie->frameInterval : 0;
    } else {
        frame = movie->clockStart ? OSTicksToMicroseconds(OSGetTime() - movie->clockStart) / movie->frameInterval : 0;
    }
    return frame;
}

BOOL movie_read(void* destination, u32 bytes) {
    u32 size;
    u8* first;
    u8* second;
    u8* read;
    u8* write;
    u32 offset;
    s32 freeBytes;
    s32 remaining;
    BOOL enabled;

    if (movieReadPos + bytes > movieFileSize) {
        return FALSE;
    }
    while (*movieAvailablePtrs[movieUseAram] < bytes) {
        if (!isMovieStreamReady() && movieUseAram) {
            preloadMovieAram();
        } else if (!movieUseAram) {
            OSSleepThread(&g_Graphic.retraceQueue);
        }
        if (movieQuitRequested) {
            return FALSE;
        }
        if (currentMovie != NULL && currentMovie->flags == MOVIE_STOPPED) {
            return FALSE;
        }
    }
    enabled = OSDisableInterrupts();
    offset = movieReadPos & 31;
    read = *movieReadPtrs[movieUseAram];
    write = *movieWritePtrs[movieUseAram];
    if (read < write) {
        first = read + offset;
        size = write - first;
        second = NULL;
    } else {
        first = read + offset;
        second = movieStreamBuf;
        size = movieStreamBuf + movieStreamBufSize - first;
    }
    OSRestoreInterrupts(enabled);
    if (bytes < size) {
        memcpy(destination, first, bytes);
    } else {
        memcpy(destination, first, size);
        memcpy((u8*)destination + size, second, bytes - size);
    }
    size = ((movieReadPos + bytes) & ~31) - (movieReadPos & ~31);
    if (size != 0) {
        if (movieUseAram) {
            consumeMovieBuffer(size);
        } else {
            consumeDiskStream(size);
        }
        if (movieUseAram) {
            freeBytes = movieRamBuffer.size - movieRamBuffer.available;
            remaining = movieStreamFileSize - movieAramRing.totalRead;
            if (freeBytes > 0) {
                if (remaining > freeBytes) {
                    refillMovieRamBuffer(freeBytes & ~31);
                } else if (movieStreamFileSize > movieAramRing.totalRead) {
                    refillMovieRamBuffer(remaining);
                }
            }
            if (movieAramRing.totalWritten < movieStreamFileSize) {
                copyMovieStreamToAram(size);
            }
        }
    }
    movieReadPos += bytes;
    return TRUE;
}

s32 movie_decodeFrame(MovieDecoder* movie, s32 frameType, u32 frameOffset) {
    u32 decodeFrames;
    u32 current;
    u32 margin;
    u8 i;
    u8 found;
    MovieSlot* spare;

    if (movie->timedFrames != 0) {
        decodeFrames = movie->decodeMicros / movie->timedFrames / movie->frameInterval;
    } else {
        decodeFrames = 0;
    }
    current = moviePlaybackFrame(movie);
    margin = current != 0 ? decodeFrames + 1 : 0;
    switch (frameType) {
    case MOVIE_FRAME_I:
    case MOVIE_FRAME_P:
        found = 0;
        for (i = 2; i < MOVIE_SLOTS; i++) {
            if (movie->planePtrs[i]->state != MOVIE_SLOT_READY || current > movie->planePtrs[i]->frame) {
                spare = movie->planePtrs[i];
                movie->planePtrs[i] = movie->planePtrs[0];
                movie->planePtrs[0] = movie->planePtrs[1];
                movie->planePtrs[1] = spare;
                found = 1;
                break;
            }
        }
        if (!found) {
            return MOVIE_FRAME_NO_SLOT;
        }
        movie->planePtrs[1]->state = MOVIE_SLOT_EMPTY;
        if (current + margin > frameOffset + movie->framePosition) {
            return MOVIE_FRAME_SKIPPED;
        }
        if ((u32)frameType == MOVIE_FRAME_I) {
            HVQM4DecodeIpic(&movie->video, movie->videoData, movie->planePtrs[1]->data);
        } else {
            if (!movie->planePtrs[0]->state) {
                return MOVIE_FRAME_SKIPPED;
            }
            HVQM4DecodePpic(&movie->video, movie->videoData, movie->planePtrs[1]->data, movie->planePtrs[0]->data);
        }
        movie->planePtrs[1]->frame = frameOffset + movie->framePosition;
        if (movie->flags == MOVIE_STOPPED) {
            return MOVIE_FRAME_DONE;
        }
        movie->planePtrs[1]->state = MOVIE_SLOT_READY;
        break;
    case MOVIE_FRAME_B:
        if (!movie->planePtrs[0]->state) {
            return MOVIE_FRAME_SKIPPED;
        }
        if (!movie->planePtrs[1]->state) {
            return MOVIE_FRAME_SKIPPED;
        }
        if (current + margin > frameOffset + movie->framePosition) {
            return MOVIE_FRAME_SKIPPED;
        }
        for (i = 2; i < MOVIE_SLOTS; i++) {
            if (movie->planePtrs[i]->state != MOVIE_SLOT_READY || current > movie->planePtrs[i]->frame) {
                movie->planePtrs[i]->state = MOVIE_SLOT_EMPTY;
                HVQM4DecodeBpic(&movie->video, movie->videoData, movie->planePtrs[i]->data,
                    movie->planePtrs[0]->data, movie->planePtrs[1]->data);
                movie->planePtrs[i]->frame = frameOffset + movie->framePosition;
                if (movie->flags == MOVIE_STOPPED) {
                    return MOVIE_FRAME_DONE;
                }
                movie->planePtrs[i]->state = MOVIE_SLOT_READY;
                return MOVIE_FRAME_DONE;
            }
        }
        return MOVIE_FRAME_NO_SLOT;
    default:
        return MOVIE_FRAME_BAD_TYPE;
    }
    return MOVIE_FRAME_DONE;
}

s32 movie_decodePacket(MovieDecoder* movie) {
    u32 size;
    u32 frameOffset;
    u32 sampleCount;
    s32 type;
    s32 format;
    OSTime start;
    u8* next;

    switch (movieDecodeStep) {
    case MOVIE_DECODE_STEP_NEXT_BLOCK:
        if (movie->videoPackets == movie->blockHeader.videoPackets && movie->audioPackets == movie->blockHeader.audioPackets) {
            movie->framePosition += movie->blockHeader.videoPackets;
            movie->blockIndex++;
            if (movie->blockIndex < movie->blockCount) {
                if (movie->flags == MOVIE_STOPPED) {
                    return MOVIE_DECODE_OK;
                }
                if (*movieAvailablePtrs[movieUseAram] < sizeof(movie->blockHeader)) {
                    movie->framePosition -= movie->blockHeader.videoPackets;
                    movie->blockIndex--;
                    return MOVIE_DECODE_FAILED;
                }
                if (!movie_read(&movie->blockHeader, sizeof(movie->blockHeader))) {
                    return MOVIE_DECODE_FAILED;
                }
                if (movie->flags == MOVIE_STOPPED) {
                    return MOVIE_DECODE_OK;
                }
                movie->audioPackets = 0;
                movie->videoPackets = 0;
            } else {
                return MOVIE_DECODE_DONE;
            }
        }
        movieDecodeStep++;
        /* fall through */
    case MOVIE_DECODE_STEP_PACKET_HEADER:
        if (*movieAvailablePtrs[movieUseAram] < sizeof(movie->packet)) {
            return MOVIE_DECODE_WAIT;
        }
        if (!movie_read(&movie->packet, sizeof(movie->packet))) {
            return MOVIE_DECODE_FAILED;
        }
        if (movie->flags == MOVIE_STOPPED) {
            return MOVIE_DECODE_OK;
        }
        movieDecodeStep++;
        /* fall through */
    case MOVIE_DECODE_STEP_PACKET_DATA:
        size = movie->packet.size;
        type = movie->packet.type;
        format = movie->packet.format;
        if (*movieAvailablePtrs[movieUseAram] < size) {
            return MOVIE_DECODE_WAIT;
        }
        switch (type) {
        case MOVIE_PACKET_VIDEO:
            if (movie->flags == MOVIE_STOPPED) {
                return MOVIE_DECODE_OK;
            }
            if (!movie_read(movie->videoData, 4)) {
                return MOVIE_DECODE_FAILED;
            }
            frameOffset = *(u32*)movie->videoData;
            if (movie->flags == MOVIE_STOPPED) {
                return MOVIE_DECODE_OK;
            }
            if (!movie_read(movie->videoData, size - 4)) {
                return MOVIE_DECODE_FAILED;
            }
            if (movie->flags == MOVIE_STOPPED) {
                return MOVIE_DECODE_OK;
            }
            for (;;) {
                start = OSGetTime();
                if (movie->flags == MOVIE_STOPPED) {
                    return MOVIE_DECODE_OK;
                }
                switch (movie_decodeFrame(movie, format, frameOffset)) {
                case MOVIE_FRAME_DONE:
                    if (movie->flags == MOVIE_STOPPED) {
                        return MOVIE_DECODE_OK;
                    }
                    movie->decodeMicros += OSTicksToMicroseconds(OSGetTime() - start);
                    movie->timedFrames++;
                    break;
                case MOVIE_FRAME_BAD_TYPE:
                    return MOVIE_DECODE_WAIT;
                case MOVIE_FRAME_NO_SLOT:
                    continue;
                case MOVIE_FRAME_SKIPPED:
                    break;
                }
                break;
            }
            movie->videoPackets++;
            break;
        case MOVIE_PACKET_AUDIO:
            if (movie->flags == MOVIE_STOPPED) {
                return MOVIE_DECODE_OK;
            }
            if (!movie_read(movie->audioData, 4)) {
                return MOVIE_DECODE_FAILED;
            }
            sampleCount = *(u32*)movie->audioData;
            if (movie->flags == MOVIE_STOPPED) {
                return MOVIE_DECODE_OK;
            }
            if (!movie_read(movie->audioData, size - 4)) {
                return MOVIE_DECODE_FAILED;
            }
            if (movie->flags == MOVIE_STOPPED) {
                return MOVIE_DECODE_OK;
            }
            next = movie->audioWrite + sampleCount * 4;
            do {
                if (next >= movie->audioEnd) {
                    next -= movie->audioEnd - movie->audioRead;
                }
            } while (movie->audioWrite < movie->audioRead && next >= movie->audioRead);
            if (movie->flags == MOVIE_STOPPED) {
                return MOVIE_DECODE_OK;
            }
            fn_800DFDD4(movie->audioData, (s16*)movie->audioWrite, movie->channels, format, sampleCount, movie->audio);
            next = (u8*)movie->audio[movie->channels - 1].dst;
            if (movie->flags == MOVIE_STOPPED) {
                return MOVIE_DECODE_OK;
            }
            movie->audioWrite = next;
            movie->audioPackets++;
            break;
        default:
            return MOVIE_DECODE_FAILED;
        }
        break;
    }
    movieDecodeStep = MOVIE_DECODE_STEP_NEXT_BLOCK;
    return MOVIE_DECODE_OK;
}

void* MovDecodeThread(void* arg) {
    MovieDecoder* movie;
    s32 i;

    OSSuspendThread(&movieDecodeThreadObj);
    movieDecodeThreadRunning = 1;
    for (;;) {
        if (movieQuitRequested) {
            break;
        }
        if ((movie = currentMovie) == NULL || !(movie->flags & MOVIE_PLAYING)) {
            continue;
        }
        movie->decoding = 1;
#if VERSION >= VERSION_JP
        movieDecodeResult = movie_decodePacket(movie);
        switch (movieDecodeResult) {
#else // the demos do not keep the result
        switch (movie_decodePacket(movie)) {
#endif
        case MOVIE_DECODE_WAIT:
            break;
        case MOVIE_DECODE_FAILED:
            OSPanic("movie.c", DEMO_VALUE(0x27C, 0x27D), "sNp_MovDecodeThread()::ERR!! broken file.\n");
            movie->flags = MOVIE_STOPPED;
            movie->decoding = 0;
            break;
        case MOVIE_DECODE_DONE:
            if (movie->mode & MOVIE_MODE_LOOP) {
                do {
                    updateMovieClock(movie);
                    if (movieQuitRequested) {
                        goto exitThread;
                    }
                } while (movie->currentFrame < movie->frameCount);
                for (i = 0; i < MOVIE_SLOTS; i++) {
                    movie->planes[i].state = MOVIE_SLOT_EMPTY;
                }
                movieReadPos = 0;
                if (!movieUseAram) {
                    startDiskStream(movie->source, movieStreamBuf, movieStreamBufSize);
                } else {
                    primeMovieBuffer();
                    movieStreamBuf = movieRamBuffer.block;
                }
                if (!startMovieBlock(movie, TRUE)) {
                    movie->flags = MOVIE_STOPPED;
                    currentMovie = NULL;
                }
            } else {
                do {
                    updateMovieClock(movie);
                    if (movieQuitRequested) {
                        goto exitThread;
                    }
                } while (movie->currentFrame < movie->frameCount);
                currentMovie = NULL;
                movie->flags = MOVIE_STOPPED;
            }
            break;
        }
        movie->decoding = 0;
    }

exitThread: // goto: leaves the do loop. A return here does not match.
    movieDecodeThreadRunning = 0;
    return NULL;
}

#if VERSION >= VERSION_JP // the demos do not have this function
BOOL movie_lastDecodeOk(void) {
    return movieDecodeResult == MOVIE_DECODE_OK;
}
#endif

BOOL MovStreamThread(MovieDecoder* movie) {
    u32 i;

    movieReadPos = 0;
    startDiskStream(movie->source, movieStreamBuf, movieStreamBufSize);
    if (movieUseAram != 0) {
        initMovieStream(-1, 0x10000);
        movieStreamBuf = movieRamBuffer.block;
        movieStreamBufSize = movieRamBuffer.size;
    }
    if (!movie_read(movie, MOVIE_HEADER_SIZE)) {
        OSPanic("movie.c", DEMO_VALUE(0x2DF, 0x2ED), "sNp_MovStreamThread()::ERR!! broken file.\n");
        return FALSE;
    }
    if (strncmp("HVQM4 1.3", movie->signature, strlen("HVQM4 1.3")) != 0) {
        for (i = 0; i != MOVIE_HEADER_SIZE; ++i) {
        }
        OSPanic("movie.c", DEMO_VALUE(0x2F2, 0x300), "sNp_MovStreamThread()::ERR!! Invalid version.\n");
        return FALSE;
    }
    movie->audioMode = AUDIO_MODE_NONE;
    if (movie->sampleRate != 0) {
        if (movie->sampleRate == MOVIE_SAMPLE_RATE_48KHZ) {
            if (AIGetDSPSampleRate() != AUDIO_MODE_48KHZ) {
                OSPanic("movie.c", DEMO_VALUE(0x2FD, 0x30B), "sNp_MovStreamThread()::ERR!! Invalid audio samples per second \n");
                return FALSE;
            }
            movie->audioMode = AUDIO_MODE_48KHZ;
        } else if (movie->sampleRate == MOVIE_SAMPLE_RATE_32KHZ) {
            if (AIGetDSPSampleRate() != AUDIO_MODE_32KHZ) {
                OSPanic("movie.c", DEMO_VALUE(0x305, 0x313), "sNp_MovStreamThread()::ERR!! Invalid audio samples per second \n");
                return FALSE;
            }
            movie->audioMode = AUDIO_MODE_32KHZ;
        } else {
            OSPanic("movie.c", DEMO_VALUE(0x30C, 0x31A), "sNp_MovStreamThread()::ERR!! Invalid audio samples per second \n");
            return FALSE;
        }
    }
    HVQM4InitSeqObj(&movie->video, movie->videoHeader);
    if (HVQM4BuffSize(&movie->video) == 0) {
        OSPanic("movie.c", DEMO_VALUE(0x316, 0x324), "sNp_MovStreamThread()::ERR!! failed to allocate the working buffer\n");
        return FALSE;
    }
    movie->width = movie->video.width;
    movie->height = movie->video.height;
    movie->top = (MOVIE_SCREEN_HEIGHT - movie->height) >> 1;
    movie->left = (MOVIE_SCREEN_WIDTH - movie->width) >> 1;
    return TRUE;
}

void* movie_controlThread(void* argument) {
    MovieDecoder* movie;
    OSMessage message;
    s32 i;

    for (;;) {
        OSReceiveMessage(&movieMessageQueue, &message, OS_MESSAGE_BLOCK);
        movie = currentMovie;
        switch ((s32)message) {
        case MOVIE_MSG_OPEN:
            if (!MovStreamThread(movie)) {
                OSSendMessage(&movieMessageQueue, NULL, OS_MESSAGE_BLOCK);
            } else {
                movieOpened = 1;
            }
            break;
        case MOVIE_MSG_PLAY:
            startMovieBlock(movie, FALSE);
            break;
        case MOVIE_MSG_STOP:
            movie->flags = MOVIE_STOPPED;
            while (movie->decoding) {
                OSSleepThread(&g_Graphic.retraceQueue);
            }
            if (!movieUseAram) {
                cancelDiskStream();
                while (g_DiskLoader.loadStatus.bytes[1] != DISK_LOAD_NONE_RUNNING) {
                }
            }
            for (i = 0; i < MOVIE_SLOTS; i++) {
                movie->planes[i].state = MOVIE_SLOT_EMPTY;
            }
            resetMoviePosition(movie);
            currentMovie = NULL;
            if (movieUseAram) {
                freeMovieStreamAram();
            }
            break;
        case MOVIE_MSG_CLOSE:
            movieHasFrame = 0;
            movieOpened = 0;
            break;
        case MOVIE_MSG_QUIT:
            movieHasFrame = 0;
            AIRegisterDMACallback(moviePrevDmaCallback);
            moviePrevDmaCallback = NULL;
            while (movieDecodeThreadRunning) {
                OSSleepThread(&g_Graphic.retraceQueue);
            }
            movieInitialized = 0;
            return NULL;
        }
    }
}

void movie_audioDMACallback(void) {
    s16* buf;
    s16* dma;
    BOOL enabled;

    moviePrevDmaCallback();
    movieAudioDmaIndex ^= 1;
    buf = (s16*)movieAudioDmaBuffers[movieAudioDmaIndex];
    dma = OSPhysicalToCached(AIGetDMAStartAddr());
    if (dma != NULL) {
        enabled = OSEnableInterrupts();
        DCInvalidateRange(dma, movieAudioDmaBytes);
        mixAudio(dma);
        DCFlushRange(dma, movieAudioDmaBytes);
        OSRestoreInterrupts(enabled);
    } else {
        AIInitDMA((u32)buf, movieAudioDmaBytes);
        enabled = OSEnableInterrupts();
        memset(buf, 0, movieAudioDmaBytes);
        mixAudio(buf);
        DCFlushRange(buf, movieAudioDmaBytes);
        OSRestoreInterrupts(enabled);
    }
}

#define RGB565(r, g, b) ((u16)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | (((b) & 0xF8) >> 3)))

/* Each 4x4 RGB565 tile stores 32 bytes, two pixels to a word. */
void YUV2RGB_(u8* y, u32* dst, s32 width, s32 height) {
    MovieColorTable* table = &yuvToRgbTable;
    u32* row;
    u8* bottom;
    u8* u;
    u8* v;
    s32 remaining;
    u8 offset;
    s32 red;
    s32 green;
    s32 blue;
    s32 left;
    s32 right;
    u8 cu;
    u8 cv;
    s32 lumaSize;
    s32 chromaSize;

    if (y == NULL) {
        OSReport("YUV->RGB Conv SrcAddr is NULL!!\n");
        for (;;) {
        }
    }
    if (dst == NULL) {
        OSReport("YUV->RGB Conv DstAddr is NULL!!\n");
        for (;;) {
        }
    }
    chromaSize = (width >> 1) * (height >> 1);
    lumaSize = width * height;
    u = y + lumaSize;
    v = u + chromaSize;
    bottom = y + width;
    remaining = width;
    do {
        offset = 0;
        row = dst;
        do {
            dst = row;
            do {
                cu = *u++;
                cv = *v++;
                red = table->redV[cv];
                green = table->greenV[cv] + table->greenU[cu];
                blue = table->blueU[cu];
                left = table->y[y[0]];
                right = table->y[y[1]];
                dst[offset] = (RGB565(table->clamp[left + red], table->clamp[left + green], table->clamp[left + blue]) << 16) |
                    RGB565(table->clamp[right + red], table->clamp[right + green], table->clamp[right + blue]);
                left = table->y[bottom[0]];
                right = table->y[bottom[1]];
                dst[offset + 2] = (RGB565(table->clamp[left + red], table->clamp[left + green], table->clamp[left + blue]) << 16) |
                    RGB565(table->clamp[right + red], table->clamp[right + green], table->clamp[right + blue]);
                y += 2;
                bottom += 2;
                cu = *u++;
                cv = *v++;
                red = table->redV[cv];
                green = table->greenV[cv] + table->greenU[cu];
                blue = table->blueU[cu];
                left = table->y[y[0]];
                right = table->y[y[1]];
                dst[offset + 1] = (RGB565(table->clamp[left + red], table->clamp[left + green], table->clamp[left + blue]) << 16) |
                    RGB565(table->clamp[right + red], table->clamp[right + green], table->clamp[right + blue]);
                left = table->y[bottom[0]];
                right = table->y[bottom[1]];
                dst[offset + 3] = (RGB565(table->clamp[left + red], table->clamp[left + green], table->clamp[left + blue]) << 16) |
                    RGB565(table->clamp[right + red], table->clamp[right + green], table->clamp[right + blue]);
                y += 2;
                bottom += 2;
                if (offset == 4) {
                    register u32* line = dst;
                    FLUSH_CACHE_LINE(line)
                }
                dst += 8;
            } while ((remaining -= 4) > 0);
            offset += 4;
            y = bottom;
            bottom += width;
            remaining = width;
        } while (offset <= 4);
    } while ((height -= 4) > 0);
    PPCSync();
}

/* A 4x4 RGBA8 tile stores the alpha and red pairs 32 bytes before green and blue. */
void YUV2RGB(u8* y, u32* dst, s32 width, s32 height) {
    MovieColorTable* table = &yuvToRgbTable;
    u32* row;
    u8* bottom;
    u8* u;
    u8* v;
    s32 remaining;
    u8 offset;
    s32 red;
    s32 green;
    s32 blue;
    s32 left;
    s32 right;
    u8 cu;
    u8 cv;

    if (y == NULL) {
        OSReport("YUV->RGB Conv SrcAddr is NULL!!\n");
        for (;;) {
        }
    }
    if (dst == NULL) {
        OSReport("YUV->RGB Conv DstAddr is NULL!!\n");
        for (;;) {
        }
    }
    u = y + width * height;
    v = u + (width >> 1) * (height >> 1);
    bottom = y + width;
    remaining = width;
    do {
        offset = 0;
        row = dst;
        do {
            dst = row;
            do {
                cu = *u++;
                cv = *v++;
                red = table->redV[cv];
                green = table->greenV[cv] + table->greenU[cu];
                blue = table->blueU[cu];
                left = table->y[y[0]];
                right = table->y[y[1]];
                dst[offset] = 0xFF00FF00 | (table->clamp[left + red] << 16) | table->clamp[right + red];
                dst[offset + 8] = ((u32)table->clamp[left + green] << 24) | (table->clamp[left + blue] << 16) |
                         (table->clamp[right + green] << 8) | table->clamp[right + blue];
                left = table->y[bottom[0]];
                right = table->y[bottom[1]];
                dst[offset + 2] = 0xFF00FF00 | (table->clamp[left + red] << 16) | table->clamp[right + red];
                dst[offset + 10] = ((u32)table->clamp[left + green] << 24) | (table->clamp[left + blue] << 16) |
                         (table->clamp[right + green] << 8) | table->clamp[right + blue];
                y += 2;
                bottom += 2;
                cu = *u++;
                cv = *v++;
                red = table->redV[cv];
                green = table->greenV[cv] + table->greenU[cu];
                blue = table->blueU[cu];
                left = table->y[y[0]];
                right = table->y[y[1]];
                dst[offset + 1] = 0xFF00FF00 | (table->clamp[left + red] << 16) | table->clamp[right + red];
                dst[offset + 9] = ((u32)table->clamp[left + green] << 24) | (table->clamp[left + blue] << 16) |
                         (table->clamp[right + green] << 8) | table->clamp[right + blue];
                left = table->y[bottom[0]];
                right = table->y[bottom[1]];
                dst[offset + 3] = 0xFF00FF00 | (table->clamp[left + red] << 16) | table->clamp[right + red];
                dst[offset + 11] = ((u32)table->clamp[left + green] << 24) | (table->clamp[left + blue] << 16) |
                         (table->clamp[right + green] << 8) | table->clamp[right + blue];
                y += 2;
                bottom += 2;
                if (offset == 4) {
                    register u32* line = dst;
                    FLUSH_CACHE_LINE(line)
                    line = dst + 8;
                    FLUSH_CACHE_LINE(line)
                }
                dst += 16;
            } while ((remaining -= 4) > 0);
            offset += 4;
            y = bottom;
            bottom += width;
            remaining = width;
        } while (offset <= 4);
    } while ((height -= 4) > 0);
    PPCSync();
}

void movie_draw(DrawCallbackNode* node) {
    static const GXColor white = { 255, 255, 255, 255 };
    f32 proj[7];
    Mtx mtx;
    MovieDecoder* movie;
    s16* verts;

    movie = currentMovie;
    if (movie != NULL) {
        GXGetProjectionv(proj);
        GXSetProjection(movieProjectionMtx, GX_ORTHOGRAPHIC);
        GXInvalidateTexAll();
        GXLoadTexObj(&movieTexObj, GX_TEXMAP0);
        GXInvalidateVtxCache();
        GXClearVtxDesc();
        GXSetVtxDesc(GX_VA_POS, GX_INDEX8);
        GXSetVtxDesc(GX_VA_TEX0, GX_DIRECT);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_POS, GX_POS_XYZ, GX_S16, 0);
        GXSetVtxAttrFmt(GX_VTXFMT0, GX_VA_TEX0, GX_TEX_ST, GX_U8, 0);
        movieQuadIndex ^= 1;
        verts = movieQuadVerts[movieQuadIndex];
        verts[0] = verts[9] = movie->left;
        verts[1] = verts[4] = movie->top;
        verts[3] = verts[6] = movie->left + movie->width - 1;
        verts[7] = verts[10] = movie->top + movie->height - 1;
        verts[2] = verts[5] = verts[8] = verts[11] = movieQuadZ;
        DCFlushRange(verts, sizeof(movieQuadVerts0));
        GXSetArray(GX_VA_POS, verts, 3 * sizeof(s16));
        GXSetChanCtrl(GX_COLOR0A0, GX_FALSE, GX_SRC_REG, GX_SRC_REG, GX_LIGHT_NULL, GX_DF_NONE, GX_AF_NONE);
        GXSetNumChans(1);
        GXSetNumTexGens(1);
        GXSetNumTevStages(1);
        GXSetChanMatColor(GX_COLOR0A0, white);
        GXSetTevOp(GX_TEVSTAGE0, GX_REPLACE);
        GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD0, GX_TEXMAP0, GX_COLOR0A0);
        PSMTXIdentity(mtx);
        GXLoadPosMtxImm(mtx, GX_PNMTX0);
        GXSetCurrentMtx(GX_PNMTX0);
        GXCallDisplayList(movieQuadDisplayList, sizeof(movieQuadDisplayList));
        GXSetProjectionv(proj);
    }
}

void movie_init(u8* buffer, u32 size) {
    if (movieInitialized != 0) {
        return;
    }
    movieStreamBuf = buffer;
    movieStreamBufSize = size;
    if (AIGetDSPSampleRate() == AUDIO_MODE_48KHZ) {
        movieAudioDmaSamples = AUDIO_DMA_SAMPLES_48KHZ;
        movieAudioDmaBytes = AUDIO_DMA_BYTES_48KHZ;
    } else {
        movieAudioDmaSamples = AUDIO_DMA_SAMPLES_32KHZ;
        movieAudioDmaBytes = AUDIO_DMA_BYTES_32KHZ;
    }
    HVQM4InitDecoder();
    currentMovie = NULL;
    movieQuitRequested = 0;
    movieFrameCallback = NULL;
    movieDecodeStep = MOVIE_DECODE_STEP_NEXT_BLOCK;
    moviePrevDmaCallback = AIRegisterDMACallback(movie_audioDMACallback);
    C_MTXOrtho(movieProjectionMtx, 0.0f, MOVIE_SCREEN_HEIGHT, 0.0f, MOVIE_SCREEN_WIDTH,
               -0.0f, -16777216.0f);
    OSInitMessageQueue(&movieMessageQueue, movieMessageBuffer, 8);
    OSCreateThread(&movieControlThreadObj, movie_controlThread, NULL, movieControlStack + sizeof(movieControlStack),
                   sizeof(movieControlStack), 0x14, OS_THREAD_ATTR_DETACH);
    OSCreateThread(&movieDecodeThreadObj, MovDecodeThread, NULL, movieDecodeStack + sizeof(movieDecodeStack),
                   sizeof(movieDecodeStack), 0x1F, OS_THREAD_ATTR_DETACH);
    OSResumeThread(&movieControlThreadObj);
    OSResumeThread(&movieDecodeThreadObj);
    movieInitialized = 1;
}

void movie_quit(void) {
    if (movieInitialized != 0) {
        movieQuitRequested = TRUE;
        OSSendMessage(&movieMessageQueue, (OSMessage)MOVIE_MSG_QUIT, OS_MESSAGE_NOBLOCK);
    }
}

BOOL movie_open(AssetLoadInstructions* source, MovieDecoder* movie, u8 format, u8 useAram) {
    s32 i;

    if (movie_isOpen()) {
        return FALSE;
    }
    movieUseAram = useAram;
    currentMovie = movie;
    movie->source = source;
    movieFileSize = source->compressedSize;
    if (movieUseAram != 0) {
        movieStreamFileSize = movieFileSize;
        if (movieRamBuffer.block != NULL) {
            freeMemoryBlock(movieRamBuffer.block);
        }
    }
    for (i = 0; i < MOVIE_SLOTS; i++) {
        currentMovie->planePtrs[i] = &currentMovie->planes[i];
    }
    currentMovie->format = format;
    if (movieDecodeThreadRunning == 0) {
        OSResumeThread(&movieDecodeThreadObj);
    }
    OSSendMessage(&movieMessageQueue, (OSMessage)MOVIE_MSG_OPEN, OS_MESSAGE_NOBLOCK);
    return TRUE;
}

BOOL movie_isOpen(void) {
    return movieOpened;
}

void movie_close(MovieDecoder* movie) {
    if (movie != NULL) {
        if (movie->flags & (MOVIE_PLAYING | MOVIE_PAUSED)) {
#if VERSION >= VERSION_JP // the demos do not check first
            if (!movie_isStopped(movie))
#endif
            {
                OSSendMessage(&movieMessageQueue, (OSMessage)MOVIE_MSG_STOP, OS_MESSAGE_NOBLOCK);
            }
        }
        OSSendMessage(&movieMessageQueue, (OSMessage)MOVIE_MSG_CLOSE, OS_MESSAGE_NOBLOCK);
    }
}

void movie_play(MovieDecoder* movie, u8 mode) {
    resumeMovie(movie, mode);
}

#if VERSION >= VERSION_JP // the demos do not have this function
void movie_pause(MovieDecoder* movie) {
    pauseMovie(movie);
}
#endif

void movie_stop(MovieDecoder* movie) {
#if VERSION >= VERSION_JP // the demos do not check first
    if (!movie_isStopped(movie))
#endif
    {
        OSSendMessage(&movieMessageQueue, (OSMessage)MOVIE_MSG_STOP, OS_MESSAGE_NOBLOCK);
    }
}

BOOL movie_isStopped(MovieDecoder* movie) {
    u32 status = movie_getStatus(movie);

    if (status == 0) {
        return TRUE;
    }
    if (status == MOVIE_STOPPED && currentMovie == NULL) {
        return TRUE;
    }
    return FALSE;
}

u32 movie_getWorkSize(MovieDecoder* movie) {
    u32 audio;
    u32 ringUnit;
    u32 pixels;
    u32 texSize;
    u32 size;
    u32 lumaPerChroma;

    size = ALIGN32(movie->videoCapacity);

    pixels = movie->video.width * movie->video.height;
    texSize = pixels << (movie->format + 1);
    texSize = ALIGN32(texSize);
    size += texSize * 2;

    audio = ALIGN32(movie->audioCapacity);
    size += audio;
    ringUnit = movieAudioDmaBytes * ((audio + movieAudioDmaBytes - 1) / movieAudioDmaBytes);
    size += ringUnit * AUDIO_RING_FACTOR;

    lumaPerChroma = movie->video.hSampling * movie->video.vSampling;
    size += ALIGN32(pixels * (lumaPerChroma + 2) / lumaPerChroma) * MOVIE_SLOTS;
    size += ALIGN32(HVQM4BuffSize(&movie->video));
    return size;
}

void movie_setWorkBuffer(MovieDecoder* movie, u8* work) {
    u32 ringUnit;
    u32 pixels;
    u32 texSize;
    u16 width;
    u16 height;
    u8 hSampling;
    u8 vSampling;
    u32 ringSize;
    u32 lumaPerChroma;
    u32 frameSize;
    s32 i;

    width = movie->video.width;
    height = movie->video.height;
    hSampling = movie->video.hSampling;
    vSampling = movie->video.vSampling;
    ringUnit = movieAudioDmaBytes * ((ALIGN32(movie->audioCapacity) + movieAudioDmaBytes - 1) / movieAudioDmaBytes);
    pixels = width * height;
    ringSize = ringUnit * AUDIO_RING_FACTOR;
    texSize = pixels << (movie->format + 1);

    HVQM4SetBuffer(&movie->video, (HVQM4Work*)work);
    movie->textures[0] = work + ALIGN32(HVQM4BuffSize(&movie->video));
    movie->textures[1] = movie->textures[0] + ALIGN32(texSize);
    memset(movie->textures[0], 0, ALIGN32(texSize) * 2);
    GXInitTexObj(&movieTexObj, movie->textures[0], width, height, movieTexFormats[movie->format], GX_CLAMP, GX_CLAMP,
                 GX_FALSE);
    movie->textureIndex = 0;
    movie->videoData = movie->textures[1] + ALIGN32(texSize);
    movie->audioData = movie->videoData + ALIGN32(movie->videoCapacity);
    memset(movie->audioData, 0, ringSize);
    lumaPerChroma = hSampling * vSampling;
    movie->audio[0].ringStart = movie->audio[1].ringStart =
        (s16*)(movie->audioStart = movie->audioData + ALIGN32(movie->audioCapacity));
    movie->audioRead = movie->audioWrite = movie->audioStart;
    movie->audio[0].ringEnd = movie->audio[1].ringEnd =
        (s16*)(movie->audioEnd = movie->planes[0].data = movie->audioStart + ringSize);
    frameSize = ALIGN32(pixels * (lumaPerChroma + 2) / lumaPerChroma);
    for (i = 1; i < MOVIE_SLOTS; i++) {
        movie->planes[i].data = movie->planes[i - 1].data + frameSize;
    }
}

u32 movie_getStatus(MovieDecoder* movie) {
    u8 flags;
    s8 error;

    if (movie == NULL) {
        return MOVIE_STATUS_NO_MOVIE;
    }
    flags = movie->flags;
    if (flags & MOVIE_STOPPED) {
        return MOVIE_STOPPED;
    }
    error = (s8)g_DiskLoader.driveStatus;
    switch (error) {
    case DVD_STATE_END:
        break;
    case DVD_STATE_FATAL_ERROR:
        return MOVIE_STATUS_FATAL_ERROR;
    default:
        return error | MOVIE_STATUS_DRIVE_ERROR;
    }
    if (flags & MOVIE_PAUSED) {
        return flags & (MOVIE_PAUSED | MOVIE_PAUSED_BY_DRIVE);
    }
    if (flags & MOVIE_PLAYING) {
        return MOVIE_PLAYING;
    }
    return 0;
}

void movie_update(void) {
    MovieDecoder* movie;
    u32 status;
    u8 i;
    OSTime ticks;
    MovieSlot* slot;

    if (!movieInitialized) {
        return;
    }
    movie = currentMovie;
    if (movie == NULL) {
        return;
    }
    if (!(movie->mode & MOVIE_MODE_AUDIO) && !(movie->flags & MOVIE_PAUSED_BY_DRIVE) && (s8)g_DiskLoader.driveStatus == DVD_STATE_COVER_OPEN) {
        pauseMovie(movie);
        movie->flags |= MOVIE_PAUSED_BY_DRIVE;
    }
    status = movie_getStatus(movie);
    if (status == (MOVIE_PAUSED | MOVIE_PAUSED_BY_DRIVE) || status == (MOVIE_STATUS_DRIVE_ERROR | DVD_STATE_COVER_CLOSED)) {
        resumeMovie(movie, movie->mode);
    }
    if (movie->flags & MOVIE_PLAYING) {
        if (movie->flags & MOVIE_BUFFERING) {
            for (i = 0; i < MOVIE_SLOTS; i++) {
                if (movie->planes[i].state != MOVIE_SLOT_READY) {
                    goto draw;
                }
            }
            if (movie->mode & MOVIE_MODE_AUDIO) {
                movie->audioPosition = 0;
            } else {
                movie->clockStart = OSGetTime();
            }
            movie->flags = MOVIE_PLAYING;
        }
        ticks = OSGetTime() - movie->clockStart;
        if (movie->mode & MOVIE_MODE_AUDIO) {
            movie->currentFrame = (movie->audioPosition * 1000000 / (movie->sampleRate * 4) +
                                   OSTicksToMicroseconds(ticks)) / movie->frameInterval;
        } else {
            movie->currentFrame = OSTicksToMicroseconds(ticks) / movie->frameInterval;
        }
        for (i = 0, slot = movie->planes; i < MOVIE_SLOTS; i++, slot++) {
            if (slot->state == MOVIE_SLOT_READY && movie->currentFrame == slot->frame) {
                u16 width;
                u16 height;
                u8* image;

                slot->state = MOVIE_SLOT_SHOWN;
                width = movie->video.width;
                height = movie->video.height;
                movie->textureIndex ^= 1;
                image = movie->textures[movie->textureIndex];
                yuv2rgbConverters[movie->format](slot->data, (u32*)image, width, height);
                GXInitTexObj(&movieTexObj, image, width, height, movieTexFormats[movie->format],
                             GX_CLAMP, GX_CLAMP, GX_FALSE);
                movieHasFrame = 1;
            }
        }
    }

draw: // goto: skips the frame loop. Structured forms do not match.
    if (movieHasFrame) {
        if (movieFrameCallback != NULL) {
            movieFrameCallback(movie->currentFrame);
        } else {
            addDrawCallback(0, &movieDrawCallbacks[movieDrawCallbackIndex]);
            movieDrawCallbackIndex ^= 1;
        }
    }
}

GXTexFmt movieTexFormats[2] = { GX_TF_RGB565, GX_TF_RGBA8 };
u8 movieAudioVolume = 100;
u16 movieAudioDmaSamples = 160;
u16 movieAudioDmaBytes = 640;
u8** movieReadPtrs[2] = { &g_DiskLoader.readPtr, (u8**)&movieRamBuffer.pos };
u8** movieWritePtrs[2] = { &g_DiskLoader.readPtr, (u8**)&movieRamBuffer.write };
u32* movieAvailablePtrs[2] = { (u32*)&g_DiskLoader.streamBytesReady, &movieRamBuffer.available };
s16* movieQuadVerts[2] = { movieQuadVerts0, movieQuadVerts1 };
MovieConverter yuv2rgbConverters[2] = { YUV2RGB_, YUV2RGB };

u32 movieFileSize;
u32 movieReadPos;
s32 movieDecodeResult;
u32 movieDrawCallbackIndex;
u8 movieQuadIndex;
void (*movieFrameCallback)(u32 frame);
AIDCallback moviePrevDmaCallback;
s32 movieAudioDmaIndex;
f32 movieQuadZ;
u8 movieHasFrame;
u8 movieUseAram;
u8 movieDecodeStep;
u8 movieInitialized;
u8 movieDecodeThreadRunning;
u8 movieOpened;
u8 movieQuitRequested;
u32 movieStreamBufSize;
u8* movieStreamBuf;
MovieDecoder* currentMovie;

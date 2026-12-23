#include <QtGlobal>
#include "CBandStyles.h"

#define KICK                    36
#define RIM                     37
#define SNARE                   38
#define TOM_LOW                 43
#define TOM_MID                 47
#define TOM_HIGH                50
#define HAT                     42
#define HAT_PEDAL               44
#define HAT_OPEN                46
#define RIDE                    51

const QVector<SBandStyle>& bandStyles(void) {
    static const QVector<SBandStyle> styles = {
        {"swing", QT_TRANSLATE_NOOP("CBandStyles", "Jazz swing"), 140, true, true, 32, 0, {4, -4, 10, 0}, {true, 0, 0.06, 0.3},
            {{RIDE, "X..x.xX..x.x"}, {HAT_PEDAL, "...x.....x.."}, {KICK, "o..o..o..o.."}, {SNARE, "..r..r..r..r"}},
            {{RIDE, "x..X.xx..X.x"}, {HAT_PEDAL, "...x.....x.."}, {KICK, "o..o..o..o.r"}, {SNARE, ".....o..r..o"}},
            {{RIDE, "X..x.x......"}, {HAT_PEDAL, "...x.....x.."}, {KICK, "o..o..x....x"}, {SNARE, "......xoxX.x"}, {TOM_LOW, "..........x."}},
            {},
            {"x-...x--....", ".....x--...y", "x--......x..", "...x-....x-.", "x-...x-....y"},
            {".....x-..x-.", "x-...x-..x-.", "..x--...x--y", "...x-...x--."}},

        {"shuffle", QT_TRANSLATE_NOOP("CBandStyles", "Blues shuffle"), 110, true, false, 33, 0, {10, 5, 6, 0}, {true, 0, 0.18, 0.5},
            {{HAT, "X.xx.xX.xx.x"}, {KICK, "x.....x.x..."}, {SNARE, "...X.....X.."}},
            {{RIDE, "X.xx.xX.xx.x"}, {KICK, "x....xx....."}, {SNARE, "...X....oX.."}},
            {{HAT, "X.xx.x......"}, {KICK, "x.....x....."}, {SNARE, "...X..xxxX.x"}, {TOM_LOW, "..........x."}},
            {"1--3--5--6--", "8--7--5--3--"},
            {"...x.....x..", "..xx....xx..", "...x....xx..", "..x..x..x..x", "x-...x...x..", "...x-...x..y"},
            {"x-...x--....", "..xx-...xx-.", "x--..x-..x.."}},

        {"bossa", QT_TRANSLATE_NOOP("CBandStyles", "Bossa nova"), 130, false, false, 32, 0, {0, 2, 6, 0}, {true, 0, 0, 0.15},
            {{HAT, "x.o.x.o.x.o.x.o."}, {KICK, "x.....o.x.....o."}, {RIM, "x.....x.....x..."}},
            {{RIDE, "x.o.x.o.x.o.x.o."}, {KICK, "x.....o.x.....o."}, {RIM, "x.....x.....x..."}, {HAT_PEDAL, "....x.......x..."}},
            {{HAT, "x.o.x.o.x......."}, {KICK, "x.....o.x.....o."}, {RIM, "x.....x........."}, {TOM_MID, "..........x.x..."}, {TOM_LOW, "..............x."}},
            {"1-----5-5-----1-", "1-----5-5-----5-"},
            {"x---..x---..x-..", "..x---..x---..y-", "x-....x---..x---"},
            {"x---..x-..x---..", "..x-..x---..x-y-"}},

        {"rock", QT_TRANSLATE_NOOP("CBandStyles", "Rock"), 120, false, false, 34, 18, {5, 2, 0, 0}, {false, 0, 0.05, 0.1},
            {{HAT, "X.x.X.x.X.x.X.x."}, {KICK, "X.......X.x....."}, {SNARE, "....X.......X..."}},
            {{RIDE, "X.x.X.x.X.x.X.x."}, {KICK, "X.....x.X.x....."}, {SNARE, "....X.......X..."}},
            {{HAT, "X.x.X.x........."}, {KICK, "X.......X......."}, {SNARE, "....X...xxxx...."}, {TOM_HIGH, "............xx.."}, {TOM_LOW, "..............xx"}},
            {"1-1-1-1-1-1-1-1-", "1-1-1-1-1-1-5-a-"},
            {"x---------------", "x-------x-------", "x-----x-..x-----", "x---..x---------"},
            {"x-----x---------", "x---x---x---x---", "x-x-..x-x-..x-y-", "X-..x-..X-..x-x-"}},

        {"ballad", QT_TRANSLATE_NOOP("CBandStyles", "Pop ballad"), 72, false, false, 33, 4, {12, 6, 8, 0}, {false, 0.7, 0, 0.3},
            {{HAT, "x.o.x.o.x.o.x.o."}, {KICK, "x.........x....."}, {RIM, "....x.......x..."}},
            {{RIDE, "x.o.x.o.x.o.x.o."}, {KICK, "x......xx......."}, {SNARE, "....x.......x..."}},
            {{HAT, "x.o.x.o........."}, {KICK, "x.......x......."}, {SNARE, "....x...x.xx...."}, {TOM_HIGH, "............x..."}, {TOM_LOW, "..............x."}},
            {"1---------1-5---", "1-------5-----a-"},
            {"x---------------", "x-------x-------"},
            {"x---x---x---x---", "x-----x-x-------"}},

        {"funk", QT_TRANSLATE_NOOP("CBandStyles", "Funk"), 100, false, false, 33, 7, {7, 0, 3, 14}, {true, 0, 0.12, 0.25},
            {{HAT, "XxxxXxxxXxxxXxxx"}, {KICK, "X..x..x...x..x.."}, {SNARE, "....X..o.o..X..o"}},
            {{HAT, "X.x.X.x.X.x.X..."}, {HAT_OPEN, "..............x."}, {KICK, "X.x....x..x....."}, {SNARE, "....X..o.o..X..o"}},
            {{HAT, "XxxxXxxx........"}, {KICK, "X..x..x.X......."}, {SNARE, "....X...xoxxxoxX"}},
            {"1-.1..8.7-.5..a-", "1-.1....5-7-8-.a"},
            {"..x...xx..x...x.", "x..x..x...x..x.."},
            {"..xx..x...xx..x.", "x.x...x..x..x..."}},

        {"reggae", QT_TRANSLATE_NOOP("CBandStyles", "Reggae"), 76, false, false, 33, 16, {10, 12, 4, 12}, {false, 0, 0, 0.1},
            {{HAT, "x.x.x.x.x.x.x.x."}, {KICK, "........X......."}, {RIM, "........X......."}},
            {{HAT, "x.xxx.x.x.xxx.x."}, {KICK, "x.......X......."}, {SNARE, "........X......."}},
            {{HAT, "x.x.x.x........."}, {KICK, "........X......."}, {SNARE, "........X.xx...."}, {TOM_HIGH, "............xx.."}, {TOM_LOW, "..............x."}},
            {"1---..1-3---5---", "..1-1---5---3-1-"},
            {"....x.......x...", "....x.......x.x.", "....x.x.....x..."},
            {"....x.x.....x.x.", "..x.x.x...x.x.x."}},

        {"country", QT_TRANSLATE_NOOP("CBandStyles", "Country"), 112, false, false, 32, 0, {-2, 0, 2, 8}, {false, 0, 0.12, 0.45},
            {{SNARE, "o.o.X.o.o.o.X.oo"}, {KICK, "x.......x......."}, {HAT_PEDAL, "....x.......x..."}},
            {{SNARE, "ooooXoooooooXooo"}, {KICK, "x.......x......."}, {HAT_PEDAL, "....x.......x..."}},
            {{SNARE, "o.o.X.o.xxxxX.X."}, {KICK, "x.......x......."}},
            {"1-------5-------", "1-------5---3-a-"},
            {"....x.......x...", "....x.x.....x...", "....x.......x.x."},
            {"....x.x.....x.x.", "..x.x.....x.x.x."}}
    };

    return styles;
}

int bandStyleIndex(const QString& id) {
    for(int i=0;i<bandStyles().size();i++) {
        if(id == bandStyles()[i].id) {
            return i;
        }
    }

    return 0;
}

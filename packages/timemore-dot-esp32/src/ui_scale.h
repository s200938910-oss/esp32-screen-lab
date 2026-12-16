#pragma once

#include <TFT_eSPI.h>
#include "brew_state.h"
#include "espresso_shot.h"

class ScaleUI {
 public:
  void begin(TFT_eSPI& display, bool (*send)(Command, uint32_t));
  void update(const ScaleState& state, uint32_t now);
  void touch(int x, int y);

 private:
  enum class Page { Main, Powder, Manual, Automatic, Ratio, EspressoCurve, PourCurve };
  enum class Mode { Espresso, Pour, Standard };
  struct Box {
    int x, y, w, h;
    int cx() const { return x + w / 2; }
    int cy() const { return y + h / 2; }
    bool hit(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
  };

  static constexpr Box EspressoClock{233, 39, 79, 40};
  static constexpr Box PourClock{8, 38, 66, 46};
  static constexpr Box PourPowder{8, 138, 98, 27};
  static constexpr Box PourRatio{110, 138, 82, 27};
  static constexpr Box PourTare{196, 138, 54, 27};
  static constexpr Box PourTimer{254, 138, 58, 27};
  static constexpr Box PourPlot{8, 104, 304, 29};
  static constexpr Box FullPlot{8, 34, 210, 128};
  static constexpr Box ChartSummary{223, 34, 89, 128};

  TFT_eSPI* lcd_ = nullptr;
  bool (*send_)(Command, uint32_t) = nullptr;
  Page page_ = Page::Main;
  ScaleState scale_;
  PowderWeighing weighing_;
  EspressoShot shot_;
  uint32_t now_ = 0;
  uint32_t drawAt_ = 0;
  uint32_t nextId_ = 0;
  uint32_t pending_ = 0;
  Command pendingCommand_ = Command::Tare;
  uint32_t seenSample_ = 0;
  const char* notice_ = nullptr;
  uint32_t noticeAt_ = 0;
  Mode mode_ = Mode::Espresso;
  bool fresh_ = false;
  bool dirty_ = false;
  bool curveDirty_ = false;
  bool manualError_ = false;
  float powder_ = 15;
  int ratio_ = DefaultRatio;
  int editRatio_ = DefaultRatio;
  char input_[7]{};
  uint8_t inputLen_ = 0;

  static constexpr int HistorySize = 300;
  float history_[HistorySize]{};
  int historyHead_ = 0;
  int historyCount_ = 0;
  uint32_t historyAt_ = 0;
  bool nextPointBreak_ = true;

  void open(Page page);
  void openManual();
  void openAutomatic();
  void request(Command command);
  void result(Outcome outcome);
  void report(const char* text);
  void redraw();
  void mainBody();
  void drawHeader();
  void metrics();
  void controls();
  void progress();
  void curve(Box box);
  void fullCurve();
  void chartSummary();
  void autoBody();
  void manualValue();
  void ratioValue();
  void record();
  void label(const char* text, int x, int y, uint16_t color, bool centered = false);
  void number(const char* text, int cx, int cy, int size, uint16_t color);
  void button(Box box, const char* title, bool primary = false);
  void card(Box box, uint16_t fill);
  void valueWithUnit(const char* value, const char* unit, int cx, int cy,
                     int size, uint16_t color);
  int numberWidth(const char* text, int size) const;
  uint16_t accent() const;
  bool pour() const { return mode_ == Mode::Pour; }
};

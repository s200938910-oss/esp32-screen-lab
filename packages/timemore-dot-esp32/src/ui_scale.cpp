#include "ui_scale.h"
#include "cn_font.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {
constexpr uint16_t rgb(int r, int g, int b) {
  return ((r & 0xf8) << 8) | ((g & 0xfc) << 3) | (b >> 3);
}
constexpr uint16_t Background = rgb(245, 242, 235);
constexpr uint16_t Paper = rgb(255, 253, 248);
constexpr uint16_t Ink = rgb(36, 37, 36);
constexpr uint16_t Muted = rgb(94, 96, 93);
constexpr uint16_t Border = rgb(214, 209, 199);
constexpr uint16_t Coffee = rgb(119, 66, 40);
constexpr uint16_t Blue = rgb(35, 70, 160);
constexpr uint16_t Track = rgb(224, 230, 244);
constexpr uint16_t Green = rgb(30, 117, 77);

constexpr int Small = 0;
constexpr int Medium = 1;
constexpr int PourTimeFont = 2;
constexpr int EspressoTimeFont = 3;
constexpr int Large = 4;
constexpr int Display = 5;

const char* linkText(Link link) {
  switch (link) {
    case Link::Searching: return "搜索中";
    case Link::Connecting: return "连接中";
    case Link::Ready: return "已连接";
    case Link::Missed: return "未找到";
    default: return "待配对";
  }
}
}

void ScaleUI::begin(TFT_eSPI& display, bool (*send)(Command, uint32_t)) {
  lcd_ = &display;
  send_ = send;
  redraw();
}

void ScaleUI::update(const ScaleState& state, uint32_t now) {
  now_ = now;
  const bool fresh = state.fresh(now);
  const bool newSample = state.sample && (state.sample != seenSample_ ||
                                          state.sampledAt != scale_.sampledAt);
  const bool headerChanged = state.link != scale_.link;
  const bool linkDataChanged = fresh != fresh_ || state.overload != scale_.overload;
  const bool timerChanged = state.running != scale_.running;
  const bool shotWasRunning = shot_.running();
  const bool numbersChanged = state.grams != scale_.grams || state.flow != scale_.flow ||
      state.seconds != scale_.seconds || state.overload != scale_.overload || fresh != fresh_;
  scale_ = state;
  fresh_ = fresh;
  seenSample_ = state.sample;

  if (pending_ && state.resultId == pending_ && state.outcome != Outcome::None) {
    result(state.outcome);
  }
  if (page_ == Page::Automatic && !pending_) {
    if (!fresh_ || scale_.overload) {
      weighing_.clear();
    } else if (newSample) {
      const float measured = weighing_.sample(state.grams, state.sampledAt);
      if (measured > 0) {
        powder_ = measured;
        request(Command::Tare);
      }
    }
  }

  if (page_ == Page::Main && mode_ == Mode::Espresso) {
    const auto stage = scale_.espresso;
    if (stage == EspressoStage::Finished) {
      if (shot_.running() && scale_.espressoResultGrams > 0) {
        shot_.sample(std::max(scale_.seconds, shot_.last().seconds), scale_.espressoResultGrams);
      }
      if (shot_.stop()) open(Page::EspressoCurve);
    } else if (stage == EspressoStage::Starting || stage == EspressoStage::Extracting) {
      if (fresh_ && newSample && !scale_.overload && scale_.grams >= 0) {
        shot_.sample(scale_.seconds, scale_.grams);
      }
    } else {
      shot_.reset();
    }
  }

  if ((page_ == Page::Main || page_ == Page::PourCurve) && pour() && fresh_ &&
      !state.overload && newSample &&
      state.running && (!historyCount_ || state.sampledAt - historyAt_ >= 1000)) {
    record();
    curveDirty_ = true;
  }
  if (!fresh_ || state.overload || !state.running) nextPointBreak_ = true;

  bool noticeExpired = notice_ && now - noticeAt_ >= 2200;
  if (noticeExpired) notice_ = nullptr;
  if (page_ == Page::Main) {
    if (headerChanged || linkDataChanged || noticeExpired) drawHeader();
    if (timerChanged || shotWasRunning != shot_.running()) controls();
    dirty_ = dirty_ || numbersChanged || shotWasRunning != shot_.running();
    if (dirty_ && now - drawAt_ >= 85) {
      metrics();
      if (pour()) {
        progress();
      }
      dirty_ = false;
      drawAt_ = now;
    }
    if (pour() && curveDirty_) {
      curve(PourPlot);
      curveDirty_ = false;
    }
  } else if (page_ == Page::PourCurve) {
    if (curveDirty_) {
      curve(FullPlot);
      curveDirty_ = false;
    }
    dirty_ = dirty_ || numbersChanged;
    if (dirty_ && now - drawAt_ >= 85) {
      chartSummary();
      dirty_ = false;
      drawAt_ = now;
    }
  } else if (page_ == Page::Automatic && now - drawAt_ >= 100) {
    autoBody();
    drawAt_ = now;
  }
}

void ScaleUI::open(Page page) {
  page_ = page;
  redraw();
}

void ScaleUI::openManual() {
  input_[0] = 0;
  inputLen_ = 0;
  manualError_ = false;
  open(Page::Manual);
}

void ScaleUI::openAutomatic() {
  weighing_.clear();
  if (fresh_ && !scale_.overload) weighing_.sample(scale_.grams, scale_.sampledAt);
  open(Page::Automatic);
}

void ScaleUI::request(Command command) {
  const bool switchingMode = command == Command::StandardMode || command == Command::EspressoMode;
  if (!send_ || (pending_ && !switchingMode)) return;
  if (switchingMode || command == Command::Pair) {
    if (!send_(command, 0)) report("操作失败");
    return;
  }
  if (!fresh_ || scale_.overload) {
    report(scale_.overload ? "称量异常" : "秤未连接");
    return;
  }
  pendingCommand_ = command;
  if (++nextId_ == 0) ++nextId_;
  pending_ = nextId_;
  if (!send_(command, pending_)) {
    result(Outcome::Failed);
  } else if (command == Command::Tare && page_ == Page::Main) {
    report("去皮中");
  }
}

void ScaleUI::result(Outcome outcome) {
  const Command completed = pendingCommand_;
  pending_ = 0;
  const bool success = outcome == Outcome::Success;
  if (page_ == Page::Automatic) open(Page::Main);
  if (success && (completed == Command::Reset || completed == Command::Tare)) {
    historyHead_ = historyCount_ = 0;
    nextPointBreak_ = true;
    dirty_ = true;
    curveDirty_ = true;
  }
  if (completed == Command::Tare) report(success ? "已归零" : "去皮失败");
  else if (!success) report("操作失败");
}

void ScaleUI::report(const char* text) {
  notice_ = text;
  noticeAt_ = now_;
  if (page_ == Page::Main) drawHeader();
}

void ScaleUI::touch(int x, int y) {
  constexpr Box mode{8, 5, 54, 28};
  constexpr Box pair{252, 5, 60, 28};
  constexpr Box espressoTimer{233, 86, 79, 36};
  constexpr Box espressoTare{233, 128, 79, 35};

  switch (page_) {
    case Page::Main:
      if (mode.hit(x, y)) {
        mode_ = mode_ == Mode::Espresso ? Mode::Pour :
                mode_ == Mode::Pour ? Mode::Standard : Mode::Espresso;
        shot_.reset();
        nextPointBreak_ = true;
        request(mode_ == Mode::Espresso ? Command::EspressoMode : Command::StandardMode);
        redraw();
      } else if (pair.hit(x, y)) {
        shot_.reset();
        request(Command::Pair);
      } else if ((pour() ? PourClock : EspressoClock).hit(x, y)) {
        if (shot_.running()) {
          shot_.reset();
          request(Command::EspressoMode);
          controls();
          metrics();
        } else {
          request(Command::Reset);
        }
      } else if ((pour() ? PourTimer : espressoTimer).hit(x, y)) {
        if (shot_.stop()) {
          request(Command::StandardMode);
          open(Page::EspressoCurve);
        } else {
          request(scale_.running ? Command::Pause : Command::Start);
        }
      } else if ((pour() ? PourTare : espressoTare).hit(x, y)) {
        request(Command::Tare);
      } else if (pour() && PourPlot.hit(x, y)) {
        open(Page::PourCurve);
      } else if (pour() && !pending_ && PourPowder.hit(x, y)) {
        open(Page::Powder);
      } else if (pour() && PourRatio.hit(x, y)) {
        editRatio_ = ratio_;
        open(Page::Ratio);
      }
      break;
    case Page::EspressoCurve:
      request(Command::EspressoMode);
      open(Page::Main);
      break;
    case Page::PourCurve:
      open(Page::Main);
      break;
    case Page::Powder:
      if (Box{20, 61, 133, 43}.hit(x, y)) openManual();
      else if (Box{167, 61, 133, 43}.hit(x, y)) openAutomatic();
      else if (Box{105, 116, 110, 33}.hit(x, y)) open(Page::Main);
      break;
    case Page::Manual:
      if (Box{218, 63, 86, 45}.hit(x, y)) {
        const float entry = std::strtof(input_, nullptr);
        if (entry >= MinPowder && entry <= MaxPowder) {
          powder_ = std::round(entry * 10.0f) / 10.0f;
          open(Page::Main);
        } else {
          manualError_ = true;
          manualValue();
        }
      } else if (Box{218, 114, 86, 44}.hit(x, y)) {
        open(Page::Main);
      } else if (Box{12, 60, 198, 104}.hit(x, y)) {
        const int col = (x - 12) / 66, row = (y - 60) / 26;
        constexpr char keys[] = "123456789.0<";
        const char key = keys[row * 3 + col];
        if (key == '<') {
          if (inputLen_) input_[--inputLen_] = 0;
        } else if (inputLen_ < sizeof(input_) - 1 &&
                   (key != '.' || !std::strchr(input_, '.'))) {
          input_[inputLen_++] = key;
          input_[inputLen_] = 0;
        }
        manualError_ = false;
        manualValue();
      }
      break;
    case Page::Automatic:
      if (pending_) break;
      if (Box{20, 120, 122, 34}.hit(x, y)) openManual();
      else if (Box{178, 120, 122, 34}.hit(x, y)) open(Page::Main);
      break;
    case Page::Ratio:
      if (Box{32, 56, 55, 43}.hit(x, y)) {
        editRatio_ = std::max(LowestRatio, editRatio_ - 1);
        ratioValue();
      } else if (Box{233, 56, 55, 43}.hit(x, y)) {
        editRatio_ = std::min(HighestRatio, editRatio_ + 1);
        ratioValue();
      } else if (Box{162, 113, 122, 37}.hit(x, y)) {
        ratio_ = editRatio_;
        open(Page::Main);
      } else if (Box{36, 113, 112, 37}.hit(x, y)) {
        open(Page::Main);
      }
      break;
  }
}

uint16_t ScaleUI::accent() const {
  return mode_ == Mode::Standard ? Green : pour() ? Blue : Coffee;
}

void ScaleUI::label(const char* text, int x, int y, uint16_t color, bool centered) {
  if (const Glyph* glyph = getLabel(text)) {
    lcd_->drawBitmap(x - (centered ? glyph->w / 2 : 0), y - glyph->h / 2,
                     glyph->pixels, glyph->w, glyph->h, color);
  }
}

int ScaleUI::numberWidth(const char* text, int size) const {
  return int(std::strlen(text)) * numberFonts[size].w;
}

void ScaleUI::number(const char* text, int cx, int cy, int size, uint16_t color) {
  const auto& font = numberFonts[size];
  int x = cx - numberWidth(text, size) / 2;
  const int stride = (font.w + 7) / 8 * font.h;
  for (const char* c = text; *c; ++c, x += font.w) {
    const char* glyph = std::strchr(numerals, *c);
    if (glyph) lcd_->drawBitmap(x, cy - font.h / 2,
        font.pixels + (glyph - numerals) * stride, font.w, font.h, color);
  }
}

void ScaleUI::valueWithUnit(const char* value, const char* unit, int cx, int cy,
                            int size, uint16_t color) {
  const int nw = numberWidth(value, size);
  const Glyph* glyph = getLabel(unit);
  const int extra = glyph ? glyph->w + 3 : 0;
  number(value, cx - extra / 2, cy, size, color);
  if (glyph) label(unit, cx + (nw - extra) / 2 + 3, cy, Muted);
}

void ScaleUI::card(Box box, uint16_t fill) {
  lcd_->fillRoundRect(box.x, box.y, box.w, box.h, 6, fill);
  lcd_->drawRoundRect(box.x, box.y, box.w, box.h, 6, Border);
}

void ScaleUI::button(Box box, const char* title, bool primary) {
  card(box, primary ? accent() : Paper);
  label(title, box.cx(), box.cy(), primary ? Paper : Ink, true);
}

void ScaleUI::redraw() {
  lcd_->startWrite();
  lcd_->fillScreen(Background);
  if (page_ == Page::Main) {
    mainBody();
  } else if (page_ == Page::EspressoCurve || page_ == Page::PourCurve) {
    fullCurve();
  } else {
    card({6, 5, 308, 160}, Paper);
    if (page_ == Page::Powder) {
      label("设置粉量", 160, 25, Ink, true);
      label("请先放好容器", 160, 45, Muted, true);
      button({20, 61, 133, 43}, "手动输入");
      button({167, 61, 133, 43}, "自动称粉", true);
      button({105, 116, 110, 33}, "取消");
    } else if (page_ == Page::Manual) {
      label("手动输入", 54, 32, Ink, true);
      card({100, 13, 201, 39}, Background);
      manualValue();
      constexpr char keys[] = "123456789.0";
      for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 3; ++col) {
          const Box box{14 + col * 66, 62 + row * 26, 62, 23};
          card(box, Background);
          const char key = keys[row * 3 + col];
          if (key) {
            const char value[]{key, 0};
            number(value, box.cx(), box.cy(), Medium, Ink);
          } else {
            label("退格", box.cx(), box.cy(), Ink, true);
          }
        }
      }
      button({218, 63, 86, 45}, "确定", true);
      button({218, 114, 86, 44}, "取消");
    } else if (page_ == Page::Automatic) {
      autoBody();
      button({20, 120, 122, 34}, "手动输入");
      button({178, 120, 122, 34}, "取消");
    } else {
      label("设置粉水比", 160, 28, Ink, true);
      const Box minus{32, 56, 55, 43};
      const Box plus{233, 56, 55, 43};
      card(minus, Background);
      card(plus, Background);
      number("-", minus.cx(), minus.cy(), Large, accent());
      number("+", plus.cx(), plus.cy(), Large, accent());
      ratioValue();
      button({36, 113, 112, 37}, "取消");
      button({162, 113, 122, 37}, "确定", true);
    }
  }
  lcd_->endWrite();
}

void ScaleUI::drawHeader() {
  const uint16_t color = !notice_ && fresh_ && !scale_.overload ? Green : Muted;
  lcd_->fillRect(67, 7, 181, 23, Background);
  const char* status = linkText(scale_.link);
  if (scale_.link == Link::Ready && !fresh_) status = "等待秤读数";
  if (fresh_ && scale_.overload) status = "称量异常";
  if (notice_) status = notice_;
  const int left = 242 - getLabel(status)->w;
  lcd_->fillCircle(left - 6, 19, 2, color);
  label(status, left, 19, color);
}

void ScaleUI::mainBody() {
  lcd_->fillRoundRect(8, 5, 54, 28, 12, accent());
  label(mode_ == Mode::Standard ? "标准" : pour() ? "手冲" : "意式", 35, 19, Paper, true);
  button({252, 5, 60, 28}, "配对");
  drawHeader();
  if (pour()) {
    card(PourClock, Paper);
    card({79, 38, 155, 46}, Paper);
    card({239, 38, 73, 46}, Paper);
    label("流速", 276, 49, Muted, true);
    label("g", 218, 63, Muted, true);
    progress();
    curve(PourPlot);
  } else {
    card({8, 39, 217, 124}, Paper);
    card(EspressoClock, Paper);
    label("重量", 24, 55, Muted);
    label("流速", 24, 140, Muted);
    label("g", 205, 97, Muted, true);
    lcd_->drawFastHLine(22, 124, 188, Border);
  }
  metrics();
  controls();
}

void ScaleUI::metrics() {
  char weight[20], flow[12], timer[9];
  if (fresh_ && !scale_.overload) {
    std::snprintf(weight, sizeof(weight), "%.1f", double(scale_.grams));
    std::snprintf(flow, sizeof(flow), "%.1f", double(scale_.flow));
  } else {
    std::strcpy(weight, "--.-");
    std::strcpy(flow, "-.-");
  }
  const unsigned seconds = fresh_ ? scale_.seconds : 0;
  std::snprintf(timer, sizeof(timer), "%02u:%02u", seconds / 60, seconds % 60);
  const Box clock = pour() ? PourClock : EspressoClock;
  int clockFont = pour() ? PourTimeFont : EspressoTimeFont;
  while (clockFont > Small && numberWidth(timer, clockFont) > clock.w - 6) --clockFont;

  lcd_->startWrite();
  lcd_->fillRect(clock.x + 3, clock.y + 7, clock.w - 6, clock.h - 14, Paper);
  number(timer, clock.cx(), clock.cy(), clockFont, Ink);
  if (pour()) {
    lcd_->fillRect(85, 44, 122, 34, Paper);
    lcd_->fillRect(243, 55, 65, 25, Paper);
    const int size = numberWidth(weight, Large) > 114 ? Medium : Large;
    number(weight, 148, 61, size, accent());
    const int flowFont = numberWidth(flow, Medium) + getLabel("g/s")->w + 3 <= 65 ?
                         Medium : Small;
    valueWithUnit(flow, "g/s", 276, 68, flowFont, Ink);
  } else {
    lcd_->fillRect(16, 67, 177, 49, Paper);
    lcd_->fillRect(57, 130, 152, 23, Paper);
    const int size = numberWidth(weight, Display) > 171 ? Large : Display;
    number(weight, 104, 92, size, accent());
    valueWithUnit(flow, "g/s", 148, 141, Medium, Ink);
  }
  lcd_->endWrite();
}

void ScaleUI::controls() {
  if (!pour()) {
    button({233, 86, 79, 36}, scale_.running || shot_.running() ? "暂停" : "计时", true);
    button({233, 128, 79, 35}, "去皮");
    return;
  }
  card(PourPowder, Paper);
  card(PourRatio, Paper);
  label("粉量", 15, 151, Muted);
  label("粉水比", 115, 151, Muted);
  char amount[10], ratio[8];
  std::snprintf(amount, sizeof(amount), "%.1f", double(powder_));
  std::snprintf(ratio, sizeof(ratio), "1:%d", ratio_);
  valueWithUnit(amount, "g", 78, 151, Small, Ink);
  number(ratio, 174, 151, Small, Ink);
  button(PourTare, "去皮");
  button(PourTimer, scale_.running ? "暂停" : "开始", true);
}

void ScaleUI::progress() {
  const float target = powder_ * ratio_;
  const float fraction = fresh_ && !scale_.overload ?
      std::clamp(scale_.grams / target, 0.0f, 1.0f) : 0.0f;
  lcd_->fillRoundRect(8, 91, 200, 7, 3, Track);
  const int filled = int(200 * fraction);
  if (filled > 0) lcd_->fillRect(8, 91, filled, 7, accent());
  lcd_->fillRect(211, 86, 101, 16, Background);
  char value[12];
  std::snprintf(value, sizeof(value), "%.1f", double(target));
  label("目标", 213, 94, Muted);
  valueWithUnit(value, "g", 276, 94, Small, Ink);
}

void ScaleUI::record() {
  if (nextPointBreak_ && historyCount_ && historyCount_ < HistorySize) {
    history_[historyHead_] = NAN;
    historyHead_ = (historyHead_ + 1) % HistorySize;
    ++historyCount_;
  }
  history_[historyHead_] = scale_.grams;
  historyHead_ = (historyHead_ + 1) % HistorySize;
  historyCount_ = std::min(HistorySize, historyCount_ + 1);
  historyAt_ = scale_.sampledAt;
  nextPointBreak_ = false;
}

void ScaleUI::curve(Box box) {
  const bool espresso = page_ == Page::EspressoCurve;
  const bool expanded = page_ != Page::Main;
  const int count = espresso ? shot_.count() : historyCount_;
  const auto weightAt = [&](int i) {
    return espresso ? shot_.point(i).grams :
        history_[(historyHead_ + HistorySize - historyCount_ + i) % HistorySize];
  };
  float maximum = espresso ? 1.0f : powder_ * ratio_;
  if (expanded) {
    for (int i = 0; i < count; ++i) maximum = std::max(maximum, weightAt(i));
  }

  lcd_->startWrite();
  card(box, Paper);
  const int left = box.x + (expanded ? 9 : 4);
  const int width = box.w - 2 * (left - box.x);
  const int bottom = box.y + box.h - (expanded ? 11 : 7);
  const int height = expanded ? box.h - 22 : 18;
  lcd_->drawFastHLine(left, bottom, width, Border);
  if (expanded) {
    lcd_->drawLine(left, bottom - height, left, bottom, Border);
    lcd_->drawFastHLine(left, bottom - height / 2, width, Border);
  }
  const int slots = std::max(expanded ? 2 : 60, count);
  const float span = float(std::max(1, int(shot_.last().seconds)));
  int lastX = -1, lastY = 0;
  for (int i = 0; i < count; ++i) {
    const float sample = weightAt(i);
    if (std::isnan(sample)) {
      lastX = -1;
      continue;
    }
    const int x = left + (espresso ? int((width - 1) * (shot_.point(i).seconds / span)) :
                                     i * (width - 1) / (slots - 1));
    const int y = bottom - int(height * std::clamp(sample / maximum, 0.0f, 1.0f));
    if (lastX >= 0) lcd_->drawLine(lastX, lastY, x, y, accent());
    lcd_->drawPixel(x, y, accent());
    lastX = x;
    lastY = y;
  }
  lcd_->endWrite();
}

void ScaleUI::fullCurve() {
  label(page_ == Page::EspressoCurve ? "萃取曲线" : "冲煮曲线", 10, 19, Ink);
  button({252, 5, 60, 25}, "返回");
  curve(FullPlot);
  card(ChartSummary, Paper);
  label("重量", ChartSummary.cx(), 54, Muted, true);
  lcd_->drawFastHLine(ChartSummary.x + 8, 100, ChartSummary.w - 16, Border);
  label("计时", ChartSummary.cx(), 117, Muted, true);
  chartSummary();
}

void ScaleUI::chartSummary() {
  const bool espresso = page_ == Page::EspressoCurve;
  const auto last = shot_.last();
  const unsigned seconds = espresso ? last.seconds : scale_.seconds;
  char weight[20], timer[9];
  if (espresso || (fresh_ && !scale_.overload)) {
    std::snprintf(weight, sizeof(weight), "%.1f", double(espresso ? last.grams : scale_.grams));
  } else {
    std::strcpy(weight, "--.-");
  }
  std::snprintf(timer, sizeof(timer), "%02u:%02u", seconds / 60, seconds % 60);
  lcd_->startWrite();
  lcd_->fillRect(ChartSummary.x + 3, 67, ChartSummary.w - 6, 28, Paper);
  lcd_->fillRect(ChartSummary.x + 3, 128, ChartSummary.w - 6, 24, Paper);
  const int weightFont = numberWidth(weight, PourTimeFont) + getLabel("g")->w + 3 <=
      ChartSummary.w - 8 ? PourTimeFont : Small;
  valueWithUnit(weight, "g", ChartSummary.cx(), 80, weightFont, accent());
  number(timer, ChartSummary.cx(), 139,
         numberWidth(timer, PourTimeFont) <= ChartSummary.w - 8 ? PourTimeFont : Small, Ink);
  lcd_->endWrite();
}

void ScaleUI::autoBody() {
  lcd_->startWrite();
  lcd_->fillRect(13, 12, 294, 103, Paper);
  const char* title = pending_ ? "正在归零" : !fresh_ ? "等待秤读数" :
                      scale_.overload ? "称量异常" :
                      weighing_.settling() ? "正在称粉" : "请放粉";
  label(title, 160, 28, Ink, true);
  if (fresh_ && !scale_.overload) {
    char w[20];
    std::snprintf(w, sizeof(w), "%.1f", double(pending_ ? powder_ : weighing_.added()));
    valueWithUnit(w, "g", 160, 66, Large, accent());
  }
  lcd_->fillRoundRect(62, 96, 196, 6, 3, Track);
  const int filled = 196 * std::min(weighing_.settledMs(), StablePowderMs) / StablePowderMs;
  if (filled) lcd_->fillRect(62, 96, filled, 6, accent());
  lcd_->endWrite();
}

void ScaleUI::manualValue() {
  lcd_->fillRect(104, 16, 190, 33, Background);
  if (manualError_) label("请输入有效粉量", 200, 32, Coffee, true);
  else valueWithUnit(inputLen_ ? input_ : "--", "g", 200, 32, Large, accent());
}

void ScaleUI::ratioValue() {
  char text[8];
  std::snprintf(text, sizeof(text), "1:%d", editRatio_);
  lcd_->fillRect(98, 55, 124, 44, Paper);
  number(text, 160, 77, Large, accent());
}

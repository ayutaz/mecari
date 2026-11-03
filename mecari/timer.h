// Copyright 2026 Google LLC.
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#ifndef MECARI_TIMER_H_
#define MECARI_TIMER_H_

#include <array>
#include <string>

#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "gloop/base/timer.h"
#include "google/protobuf/repeated_ptr_field.h"
#include "subako_nlp/structured_perceptron/evaluation.pb.h"

namespace mecari {
namespace evaluation {

class Timer {
 public:
  // Timing info is stored in `metrics`.
  explicit Timer(
      google::protobuf::RepeatedPtrField<::subako_nlp::evaluation::Metric>*
          metrics)
      : name_(nullptr), metrics_(metrics) {}
  ~Timer() { Stop(); }

  Timer(const Timer&) = delete;
  Timer& operator=(const Timer&) = delete;

  // Starts timer with the name `name`.
  void Start(absl::string_view name) {
    Stop();
    name_ = name.data();
    cpu_timer_.Start();
    wall_timer_.Start();
  }

  // Records CPU and wall times with `name`.
  void Stop() {
    if (!name_) return;

    cpu_timer_.Stop();
    wall_timer_.Stop();

    const double cpu = cpu_timer_.Get();
    const double wall = wall_timer_.Get();

    auto add_metric = [this](absl::string_view name, float value) {
      auto* metric = metrics_->Add();
      metric->set_name(name);
      metric->set_float_value(value);
      metric->set_loss_metric(true);
    };

    add_metric(absl::StrCat("performance/", name_, "/cpu"), cpu);
    add_metric(absl::StrCat("performance/", name_, "/wall"), wall);

    cpu_timer_.Reset();
    wall_timer_.Reset();

    name_ = nullptr;
  }

  static std::array<std::string, 2> MetricsNames(absl::string_view timer_name) {
    return {{absl::StrCat("performance/", timer_name, "/cpu"),
             absl::StrCat("performance/", timer_name, "/wall")}};
  }

 private:
  const char* name_;
  CycleTimer cpu_timer_;
  WallTimer wall_timer_;
  google::protobuf::RepeatedPtrField<::subako_nlp::evaluation::Metric>*
      metrics_;
};

}  // namespace evaluation
}  // namespace mecari
#endif  // MECARI_TIMER_H_

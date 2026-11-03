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

#ifndef MECARI_TRAINER_LATTICE_BUILDER_H_
#define MECARI_TRAINER_LATTICE_BUILDER_H_

#include <algorithm>
#include <cstddef>
#include <vector>

#include "absl/algorithm/container.h"
#include "absl/functional/function_ref.h"
#include "absl/log/check.h"
#include "absl/status/status.h"
#include "gloop/thread/fiber/bundle.h"
#include "gloop/thread/fiber/channel.h"
#include "google/protobuf/repeated_ptr_field.h"
#include "mecari/corpus.pb.h"

namespace mecari {

// Builds lattices. Owns the allocator.
template <typename AnalyzerT>
class BaseTrainerLatticeBuilder {
 public:
  using analyzer_type = AnalyzerT;
  using LatticeT = typename AnalyzerT::lattice_type;
  using AllocatorT = typename LatticeT::allocator_type;

  explicit BaseTrainerLatticeBuilder(const AnalyzerT* analyzer)
      : allocator_(AllocatorT::NEVER_DELETE), analyzer_(analyzer) {}

  BaseTrainerLatticeBuilder(BaseTrainerLatticeBuilder&&) noexcept = default;

  // Builds a lattice. The builder must outlive the lattice.
  //
  // `unknown_tokens` stores the UNK tokens that are added to the lattice to
  // keep lattice consistent.
  absl::Status Build(const AnnotatedSentence& sentence, LatticeT& lattice,
                     TextDictionary* unknown_tokens) {
    lattice.SetAllocator(&allocator_);
    return absl::OkStatus();
  }

  const AllocatorT& allocator() const { return allocator_; }

 protected:
  const AnalyzerT& analyzer() const { return *analyzer_; }

 private:
  AllocatorT allocator_;
  const AnalyzerT* analyzer_;
};

// Builds lattices in parallel.
// Each builder owns its allocator.
template <typename LatticeBuilderT>
class BaseParallelTrainerLatticeBuilder {
 public:
  using AnalyzerT = typename LatticeBuilderT::analyzer_type;
  using LatticeT = typename AnalyzerT::lattice_type;
  using AllocatorT = typename LatticeT::allocator_type;

  template <typename... Args>
  BaseParallelTrainerLatticeBuilder(std::size_t num_threads,
                                    const AnalyzerT* analyzer, Args&&... args) {
    builders_.reserve(num_threads);
    allocators_.reserve(num_threads);
    for (std::size_t i = 0; i < num_threads; ++i) {
      builders_.emplace_back(analyzer, std::forward<Args>(args)...);
      allocators_.push_back(&builders_.back().allocator());
    }
  }

  // Constructs and populates lattices in parallel.
  // The builder must outlive the lattices.
  absl::Status Build(
      const TrainingCorpus& corpus, TextDictionary* unknown_tokens,
      absl::FunctionRef<absl::Status(std::size_t i, LatticeT&& lattice,
                                     std::size_t shard_id)>
          func) {
    const std::size_t total_size = corpus.sentences_size();
    std::vector<TextDictionary> lattices_unknown_tokens(total_size);
    if (total_size == 0) return absl::OkStatus();
    {
      const std::size_t num_workers =
          std::min<std::size_t>(builders_.size(), total_size);
      thread::Channel<std::size_t> channel(total_size);
      for (std::size_t i = 0; i < total_size; ++i) {
        channel.writer()->Write(i);
      }
      channel.writer()->Close();

      {
        thread::Bundle bundle;
        for (std::size_t worker_i = 0; worker_i < num_workers; ++worker_i) {
          bundle.Add([&, worker_i]() {
            std::size_t i;
            while (channel.reader()->Read(&i)) {
              LatticeT lattice;
              CHECK_OK(builders_[worker_i].Build(corpus.sentences(i), lattice,
                                                 &lattices_unknown_tokens[i]));
              CHECK_OK(func(i, std::move(lattice), worker_i));
            }
          });
        }
        bundle.JoinAll();
      }
    }

    for (auto& lattice_unknown_tokens : lattices_unknown_tokens) {
      absl::c_move(*lattice_unknown_tokens.mutable_entries(),
                   google::protobuf::RepeatedFieldBackInserter(
                       unknown_tokens->mutable_entries()));
    }
    return absl::OkStatus();
  }

  const std::vector<LatticeBuilderT>& builders() const { return builders_; }

  const std::vector<const AllocatorT*>& allocators() const {
    return allocators_;
  }

 private:
  std::vector<LatticeBuilderT> builders_;
  std::vector<const AllocatorT*> allocators_;
};

}  // namespace mecari
#endif  // MECARI_TRAINER_LATTICE_BUILDER_H_

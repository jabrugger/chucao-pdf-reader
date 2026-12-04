#pragma once
#include <algorithm>
#include <deque>
#include <functional>
#include <utility>

// The worker owns synchronization. Foreground jobs never wait behind queued previews
// or a document-wide search count; background jobs yield after each page.
class PdfJobQueue {
    struct BackgroundJob { std::function<void()> run; bool thumbnail; };
    std::deque<std::function<void()>> foreground_;
    std::deque<BackgroundJob> background_;
public:
    bool Empty() const { return foreground_.empty() && background_.empty(); }
    size_t BackgroundCount() const { return background_.size(); }
    void Push(std::function<void()> job) { foreground_.push_back(std::move(job)); }
    void PushBackground(std::function<void()> job, bool thumbnail = false) {
        background_.push_back({std::move(job), thumbnail});
    }
    void CancelThumbnails() {
        background_.erase(std::remove_if(background_.begin(), background_.end(),
            [](const BackgroundJob& job) { return job.thumbnail; }), background_.end());
    }
    std::function<void()> Take() {
        if (!foreground_.empty()) {
            auto job = std::move(foreground_.front()); foreground_.pop_front(); return job;
        }
        auto job = std::move(background_.front().run); background_.pop_front(); return job;
    }
};

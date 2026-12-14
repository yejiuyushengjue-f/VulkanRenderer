#include "Render/Renderer.hpp"

#include "Core/VulkanContext.hpp"
#include "Core/VulkanDevice.hpp"

#include <fstream>
#include <iomanip>
#include <iostream>

namespace vr {

void Renderer::beginBenchmark()
{
    require(instanceCount_ && measurements_.empty(), "Expected a fresh instance batch");
    measurements_.resize(BenchmarkSchedule::frames);
    const auto family = device_->queueFamilies().graphicsPresent;
    timestampBits_ = device_->physical().getQueueFamilyProperties().at(family).timestampValidBits;
    const float period = device_->properties().limits.timestampPeriod;
    if (timestampBits_) {
        require(timestampBits_ <= 64 && period > 0, "Invalid timestamp properties");
        timestamps_ = vk::raii::QueryPool(device_->logical(), {
            .queryType = vk::QueryType::eTimestamp, .queryCount = 2 * BenchmarkSchedule::frames});
    } else {
        std::cout << "GPU timestamps unavailable on graphics queue; CPU only\n";
    }
    require(glfwGetTimerFrequency() != 0, "CPU timer unavailable");
    const auto extent = swapchain_.extent();
    std::cout << "extent=" << extent.width << 'x' << extent.height
              << " present=" << vk::to_string(swapchain_.presentMode())
              << " images=" << swapchain_.imageCount() << " inFlight=" << kFramesInFlight
              << " validation=" << VulkanContext::validationEnabled()
              << " driverVersion=" << device_->properties().driverVersion
              << " cpuHz=" << glfwGetTimerFrequency()
              << " graphicsFamily=" << family << " timestampValidBits=" << timestampBits_
              << " timestampPeriodNs=" << period << std::endl;
}

void Renderer::finishBenchmark(const std::filesystem::path& output)
{
    require(measurementIndex_ == BenchmarkSchedule::frames, "Incomplete benchmark");
    // Drain once, outside all timed intervals. No per-frame host query waits.
    device_->waitIdle();
    struct Stamp { uint64_t ticks; uint64_t available; };
    std::vector<Stamp> stamps;
    if (timestampBits_) {
        stamps.resize(measurementIndex_ * 2);
        const auto result = timestamps_.getResults(0, static_cast<uint32_t>(stamps.size()),
            stamps.size() * sizeof(Stamp), stamps.data(), sizeof(Stamp),
            vk::QueryResultFlagBits::e64 | vk::QueryResultFlagBits::eWithAvailability);
        require(result == vk::Result::eSuccess, "Timestamp readback failed");
        for (const auto& stamp : stamps) require(stamp.available != 0, "Missing timestamp");
    }
    const double period = device_->properties().limits.timestampPeriod;
    const auto mask = timestampBits_ ? (~uint64_t{0} >> (64 - timestampBits_)) : 0;
    const auto cpuHz = glfwGetTimerFrequency();
    std::ofstream csv(output);
    csv.exceptions(std::ios::failbit | std::ios::badbit);
    csv << "frame,round,position,phase,path,instances,main_draws,shadow_draws,cpu_ticks,cpu_hz,cpu_ns,"
           "valid_bits,period_ns,start_tick,end_tick,gpu_ns\n" << std::setprecision(17);
    for (uint32_t i = 0; i < measurementIndex_; ++i) {
        const auto& m = measurements_[i];
        csv << i + 1 << ',' << BenchmarkSchedule::round(i) << ',' << i / BenchmarkSchedule::block % 2 + 1
            << ',' << (i % BenchmarkSchedule::block < BenchmarkSchedule::warmup ? "warmup" : "sample")
            << ',' << (m.batchSize == 1 ? "baseline" : "instanced")
            << ',' << m.draws.instances << ',' << m.draws.main << ',' << m.draws.shadow
            << ',' << m.cpuTicks << ',' << cpuHz << ',' << m.cpuTicks * 1.0e9 / cpuHz
            << ',' << timestampBits_ << ',';
        if (timestampBits_) {
            const auto start = stamps[2 * i].ticks & mask;
            const auto end = stamps[2 * i + 1].ticks & mask;
            csv << period << ',' << start << ',' << end << ',' << ((end - start) & mask) * period;
        } else {
            csv << ",,,";
        }
        csv << '\n';
    }
    csv.close();
}

} // namespace vr

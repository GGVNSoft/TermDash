#pragma once

#include <string>
#include <vector>
#include <cstdint>
#include <unordered_map>

struct CpuStats {
    uint64_t user = 0, nice = 0, system = 0, idle = 0;
    uint64_t iowait = 0, irq = 0, softirq = 0, steal = 0;

    uint64_t total() const {
        return user + nice + system + idle + iowait + irq + softirq + steal;
    }
    uint64_t active() const {
        return total() - (idle + iowait);
    }
};

struct MemInfo {
    uint64_t total_kb = 0;
    uint64_t available_kb = 0;
    uint64_t used_kb = 0;
    double usage_percent = 0.0;
};

struct DiskInfo {
    std::string mount_point;
    uint64_t total_bytes = 0;
    uint64_t used_bytes = 0;
    double usage_percent = 0.0;
};

struct NetStats {
    uint64_t rx_bytes = 0;
    uint64_t tx_bytes = 0;
};

struct NetSpeed {
    std::string interface;
    double rx_kbps = 0.0;
    double tx_kbps = 0.0;
};

struct ProcessInfo {
    int pid = 0;
    std::string name;
    char state = '?';
    double cpu_percent = 0.0;
    uint64_t mem_rss_kb = 0;
    double mem_percent = 0.0;
};

class SystemMonitor {
public:
    SystemMonitor();

    double getCpuUsage();
    MemInfo getMemInfo();
    std::vector<DiskInfo> getDisksInfo();
    std::vector<NetSpeed> getNetSpeed(double delta_seconds);
    std::string getUptime();

    
    std::vector<ProcessInfo> getProcesses(bool sort_by_mem = false);

private:
    CpuStats prev_cpu_;
    uint64_t prev_total_cpu_ticks_ = 0;
    std::vector<std::pair<std::string, NetStats>> prev_net_;
    std::unordered_map<int, uint64_t> prev_proc_ticks_;
    long num_cpus_ = 1;

    CpuStats readCpuStats();
    std::vector<std::pair<std::string, NetStats>> readNetStats();
};

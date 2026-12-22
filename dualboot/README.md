# 双系统适配

本机验证布局为 A 槽 Android（MintChocoROM），B 槽 UniXNU 经 DarwinBoot 启动 XNU，系统和持久化 Data 位于 unixnu 分区。布局是单机记录，其他设备须独立核对。

active-ro-02 相关头文件和插入片段提供只读状态。kern.tb710fu_observe_v1、kern.tb710fu_boot_source_v1、kern.tb710fu_ufs_caps_v1 预期长度分别为 72、64、16 字节。调用方遇到未知版本、长度不符或证据冲突应停止。这里不包含切槽工具或后续实验选择器。

更新前核对实际槽位、成功标志和重试余量，独立备份分区表、启动组件和用户数据。本机曾在保留 boot_b 的条件下配对更新 vendor_boot_b 与 vbmeta_b。回退必须使用同一设备、同一启动链、同一轮验证过的原配对并完整回读。不要覆盖 A 槽、重建 GPT、格式化 userdata 或 unixnu。启动镜像回退无法恢复被擦除的数据。

#
# Copyright (C) 2022-2026 Intel Corporation
#
# SPDX-License-Identifier: MIT
#

add_benchmark(p2p_benchmark l0 all)
add_benchmark_dependency_on_workload(p2p_benchmark p2p_ipc_copy_workload_l0 l0)

/*
 * Copyright (C) 2026 Intel Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 */

#pragma once

#include "framework/argument/abstract/argument.h"

#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>

struct NumaNodeArgument : Argument {
    using Argument::Argument;
    static constexpr uint32_t maxNode = 1023u;

    enum class Mode {
        None,
        Auto,
        Node,
    };

    NumaNodeArgument &operator=(Mode newMode) {
        this->mode = newMode;
        this->node = 0u;
        markAsParsed();
        return *this;
    }

    bool validate() const override {
        return this->valid;
    }

    bool isAuto() const { return this->mode == Mode::Auto; }
    std::optional<uint32_t> getNode() const {
        return this->mode == Mode::Node ? std::optional<uint32_t>{this->node} : std::nullopt;
    }

  protected:
    std::string toStringValue() const override {
        switch (this->mode) {
        case Mode::Auto:
            return "auto";
        case Mode::Node:
            return std::to_string(this->node);
        default:
            return "";
        }
    }

    void parseImpl(const std::string &valueToParse) override {
        this->mode = Mode::None;
        this->node = 0u;
        this->valid = true;

        if (valueToParse == "auto") {
            this->mode = Mode::Auto;
            return;
        }

        const bool allDigits = !valueToParse.empty() && valueToParse.find_first_not_of("0123456789") == std::string::npos;
        errno = 0;
        const unsigned long long parsedNode = allDigits ? std::strtoull(valueToParse.c_str(), nullptr, 10) : 0u;
        if (!allDigits || errno == ERANGE || parsedNode > maxNode) {
            std::cerr << "Invalid numaNode \"" << valueToParse << "\": expected auto or a NUMA node index 0-" << maxNode << "\n";
            this->valid = false;
            return;
        }
        this->mode = Mode::Node;
        this->node = static_cast<uint32_t>(parsedNode);
    }

    Mode mode = Mode::None;
    uint32_t node = 0u;
    bool valid = true;
};

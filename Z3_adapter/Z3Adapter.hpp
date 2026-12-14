#pragma once
#include "VerificationTypes.hpp"
#include <vector>
#include <string>

class Z3Adapter 
{
public:
    explicit Z3Adapter(z3::context& ctx) : ctx_(ctx) {}

    std::vector<VCResult> verify(const std::vector<std::pair<std::string, z3::expr>>& vcs);

private:
    z3::context& ctx_;
    std::string extract_model(z3::model& m);
};
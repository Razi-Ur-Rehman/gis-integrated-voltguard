#pragma once
/**
 * @file PredictionModelFactory.h
 * @brief Factory Method that creates a prediction model from its kind.
 */

#include <memory>
#include <string>

#include "voltguard/models/FeederPattern.h"
#include "voltguard/prediction/PredictionModel.h"

namespace voltguard {

class PredictionModelFactory {
public:
    static std::unique_ptr<PredictionModel> create(ModelKind kind, const FeederPattern& feederPattern);

    /// Accepts "fixed", "historical", "weighted" (and the full names). Throws ConfigurationException.
    static ModelKind parseKind(const std::string& text);

    static std::string displayName(ModelKind kind);
};

}  // namespace voltguard

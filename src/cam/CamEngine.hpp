// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 DegPlus

#pragma once

#include <vector>
#include <string>
#include <memory>
#include <functional>
#include <nlohmann/json.hpp>
#include "core/Types.hpp"
#include "core/Polyline.hpp"
#include "db/ToolDatabase.hpp"
#include "geometry/HalftoneEngine.hpp"
#include "relief/HeightfieldMatrix.hpp"
#include "postp/PostProcessor.hpp"

namespace degmill::cam {

struct Toolpath;

enum class ProfileSide {
    Outside,
    Inside,
    Along
};

enum class PocketStrategy {
    Raster,
    Offset,
    AdaptiveOffset,
    Trochoidal = AdaptiveOffset,
    Spiral
};

enum class PocketDirection {
    Climb,
    Conventional
};

enum class PocketStartPoint {
    Inside,
    Outside
};

enum class LeadType {
    Linear,
    CircularArc
};

enum class RampType {
    Spiral,
    ZigZag,
    Smooth
};

enum class CutSequenceMode {
    Optimise,
    TextOrder,
    LeftToRight,
    RightToLeft,
    BottomToTop,
    TopToBottom,
    SpiralOut,
    SpiralIn,
    Manual
};

struct CutSequenceParams {
    CutSequenceMode mode{CutSequenceMode::Optimise};
    bool            manualMode{false};
    bool            lockStartPoints{true};
    std::vector<core::Point2D> guidePoints;
};

struct RampParams {
    bool     enabled{false};
    RampType type{RampType::ZigZag};
    double   maxAngle{10.0};       // degrees (Max Ramp Angle A)
    double   maxLength{10.0};      // mm (Max Ramp Length L)
    double   minLength{0.0};       // mm (Min Ramp Length Lmin)
    double   startHeight{1.0};     // mm (Zig Start Height S above current pass)
    bool     useMaxAngle{true};
    bool     useMaxLength{true};
    bool     useMinLength{true};
    bool     useStartHeight{true};
};

struct HoldingTab {
    double x{0.0};
    double y{0.0};
    double width{10.0};     // mm along vector
    double thickness{3.0}; // mm remaining above stock bottom
    bool is3D{true};        // 3D triangular tab or 2D rectangular tab
};

struct ProfileParams {
    ProfileSide side{ProfileSide::Outside};
    CutSequenceParams sequence; // Cutting sequence ordering
    double startDepth{0.0};     // Z top (0.0)
    double targetDepth{-5.0};   // Total cutting depth (negative Z)
    double safeZ{5.0};
    double homeX{0.0};          // Home / Start / End X position (mm)
    double homeY{0.0};          // Home / Start / End Y position (mm)
    double homeZ{10.0};         // Home / Start / End Z position (mm)
    double plungeRate{600.0};
    double feedRate{2000.0};
    double spindleSpeed{18000.0};
    int    toolNumber{1};
    double allowance{0.0};      // Extra radial stock offset in mm
    bool   sharpCorners{false}; // Preserve sharp miter corners vs rounded by tool radius
    bool   climbCutting{true};  // Climb (concordante) vs conventional (discordante)
    double tolerance{0.01};     // Curve discretization tolerance in mm

    // Special moves
    bool       addRamping{false};    // Ramping enabled flag (synced with ramp.enabled)
    double     rampAngle{10.0};      // Legacy angle
    RampParams ramp;                 // Canonical ramping parameters
    bool     addLeadInOut{false};
    bool     leadInOnly{false};    // No Lead Out
    LeadType leadType{LeadType::Linear};
    double   leadDistance{5.0};    // mm (Distance D)
    double   leadOvercut{0.0};     // mm (Overcut O)
    double   leadEntryAngle{45.0}; // degrees (Linear Entry Angle)
    double   leadExitAngle{45.0};  // degrees (Linear Exit Angle)
    bool     leadRamp{false};      // Ramp from Surface
    double   leadRadius{5.0};      // mm (Circular Arc Radius R)
    bool     leadAutoPlacement{true}; // Automatic Placement

    // Holding Tabs
    bool   addHoldingTabs{false};
    double tabWidth{5.0};       // mm
    double tabThickness{1.5};   // mm
    int    tabCount{4};
    bool   tabIs3D{true};
    std::vector<HoldingTab> tabs;

    // Final Pass (CAD/CAM standard: Espessura e Sobremetal do Passo Final)
    bool   hasFinalPass{false};
    double finalPassThickness{0.0};  // mm remaining in Z for final finish pass
    double finalPassAllowance{0.0};  // mm radial allowance left during roughing passes to be shaved off on final pass
    double finalPassFeedRate{0.0};   // Optional custom feed rate (mm/min) for final pass (if 0.0, uses feedRate)

    // Advanced Multi-Stage Mode (Roughing stage + Finishing pass)
    bool   hasAdvancedMode{false};
    double roughingDepthLimit{-4.0}; // Z depth limit for roughing (negative Z)
    double roughingAllowance{0.5};   // Radial allowance during roughing (mm)
    double roughingFeedRate{2000.0}; // Feed rate during roughing (mm/min)
    double finishingFeedRate{1000.0};// Feed rate during final finish pass (mm/min)
};

struct PocketParams {
    PocketStrategy   strategy{PocketStrategy::Offset};
    PocketDirection  direction{PocketDirection::Climb};
    PocketStartPoint startPoint{PocketStartPoint::Inside};
    double           rasterAngle{0.0};       // degrees (0 - 360)
    double           startDepth{0.0};        // Z top (0.0)
    double           targetDepth{-5.0};      // Target pocket depth (negative Z)
    double           safeZ{5.0};
    double           homeX{0.0};
    double           homeY{0.0};
    double           homeZ{10.0};
    double           stepoverPercent{40.0};  // % of tool diameter
    double           stepoverDistance{2.4};  // mm
    double           stepdown{3.0};          // mm per pass in Z
    double           plungeRate{600.0};
    double           feedRate{2400.0};
    double           spindleSpeed{18000.0};
    int              toolNumber{1};
    double           allowance{0.0};         // mm radial allowance on walls/islands
    double           tolerance{0.01};        // mm curve tolerance
    bool             profilePass{true};      // Cleanup profile pass along walls and islands
    bool             profilePassCustomFeed{false}; // Use dedicated feed rate for profile cleanup pass
    double           profilePassFeedRate{0.0};     // mm/min feed rate for profile cleanup pass

    // Continuous stay-down moves
    bool             stayDown{true};         // Stay down at cut depth between adjacent passes (moves at cutting feed rate)
    double           maxStayDownDistance{30.0}; // mm max distance for direct stay-down link before retracting to Safe Z

    // Adaptive Offset & Helical Ramp parameters
    double           helicalRampAngle{2.5};         // degrees ramp angle per revolution (default 2.5°)
    double           helicalRampRadius{0.0};        // mm radius of helical entry (0.0 = auto from tool radius)
    double           helicalPlungeFeedRate{800.0};  // mm/min feed rate during helical descent
    double           stayDownFastFeedRate{3500.0};  // mm/min feed rate for floor transitions
    double           trochoidStepoverPercent{20.0}; // legacy alias
    double           trochoidStepoverDistance{1.2}; // legacy alias
    double           trochoidRadius{0.0};           // legacy alias
    double           nonCuttingFeedRate{3500.0};    // legacy alias

    // Special moves
    bool             addRamping{false};
    RampParams       ramp;
};

struct VCarveParams {
    double startDepth{0.0};     // Surface Z start depth (0.0)
    bool   limitMaxDepth{false};// If true, flat bottom clamping
    double maxDepth{3.0};       // Maximum cutting depth (mm, positive value)
    double tolerance{0.01};     // Curve discretization tolerance (mm)
    double safeZ{5.0};
    double homeX{0.0};
    double homeY{0.0};
    double homeZ{10.0};
    double feedRate{1800.0};
    double plungeRate{600.0};
    double spindleSpeed{18000.0};
    int    toolNumber{1};
    double stepdown{3.0};       // Stepdown for multi-pass carving (mm)
    double stepover{0.0};       // Stepover for flat floor clearing (mm, 0.0 = tool default)
    bool   profilePass{true};   // Profile cleanup pass along floor perimeter and island walls
    CutSequenceParams sequence; // Ordering sequence
};

enum class DrillCentreMode {
    CircularVectors, // Selected circular vectors within tolerance
    AllVectors,      // Bounding box center of all selected vectors
    AllNodes,        // Every node/vertex of all selected vectors
    ToolpathPlunges  // Plunge positions of a reference toolpath
};

struct DrillingParams {
    double            startDepth{0.0};       // Surface Z start depth (0.0)
    double            finishDepth{5.0};      // Target hole depth (mm, positive value)
    double            plungeClearance{2.0};  // mm rapid plunge clearance above material
    DrillCentreMode   centreMode{DrillCentreMode::CircularVectors};
    double            circleTolerance{0.05}; // mm tolerance to identify circular vectors
    double            toolpathOffsetZ{0.0};  // mm offset for toolpath plunges
    bool              usePeckDrilling{false};// Enable peck drilling cycles
    double            retractionZ{2.0};      // mm retraction height above material to clear chips
    double            safeZ{5.0};
    double            homeX{0.0};
    double            homeY{0.0};
    double            homeZ{10.0};
    double            plungeRate{600.0};
    double            feedRate{1800.0};
    double            spindleSpeed{18000.0};
    int               toolNumber{1};
    double            stepdown{3.0};         // Peck stepdown (mm)
    CutSequenceParams sequence;
};

struct HoleTarget {
    core::Point2D position;
    double startZ{0.0};
    double finishZ{-5.0};
};

enum class ReliefMachiningArea {
    WholeRelief,
    SelectedVectors,
    AutomaticBoundary
};

enum class ReliefVectorBoundaryMode {
    ToolCenterOnBoundary,
    ToolInsideBoundary
};

enum class ReliefBoundaryOffsetDirection {
    Inward,
    Outward
};

enum class ReliefStrategy {
    Raster,
    Offset
};

enum class ReliefCutDirection {
    Climb,
    Conventional
};

enum class ReliefOffsetDirection {
    InsideOut,
    OutsideIn
};

struct Relief3DParams {
    ReliefMachiningArea area{ReliefMachiningArea::WholeRelief};
    bool insideVector{true}; // true = inside vector, false = outside
    ReliefVectorBoundaryMode boundaryMode{ReliefVectorBoundaryMode::ToolCenterOnBoundary};
    ReliefBoundaryOffsetDirection boundaryOffsetDirection{ReliefBoundaryOffsetDirection::Inward};
    double vectorBoundaryOffset{0.0}; // mm (>= 0.0, applied inward/outward from tool center)

    ReliefStrategy strategy{ReliefStrategy::Raster};
    double rasterAngle{0.0}; // degrees (0 to 360)
    ReliefCutDirection cutDirection{ReliefCutDirection::Climb};
    ReliefOffsetDirection offsetDirection{ReliefOffsetDirection::InsideOut};

    core::Point2D modelOriginOffset{0.0, 0.0}; // Offset from World coordinates to internal Heightfield coordinates (e.g. minPoint of physicalBounds())

    double stepover{0.5}; // mm
    double tolerance{0.01}; // mm
    double safeZ{5.0};
    double homeX{0.0};
    double homeY{0.0};
    double homeZ{10.0};
    double feedRate{2200.0};
    double plungeRate{800.0};
    double spindleSpeed{18000.0};
    int toolNumber{1};

    // Smooth stay-down connection options
    bool useStayDown{true};
    double maxStayDownDistance{0.0}; // mm (0.0 = automatic proportional limit based on tool diameter & stepover)
    double stayDownLift{0.0}; // mm above relief (0.0 = draped directly on 3D relief surface)

    // Lead / Ramping
    bool useRamping{false};
    double rampAngle{15.0}; // degrees

    // Allowance / Offset from surface
    double machiningAllowance{0.0}; // mm

    // Material Z Zero and positioning
    core::ZZeroPosition zZeroPosition{core::ZZeroPosition::Direct};
    double modelTopOffset{0.0};
    double modelBottomOffset{0.0};

    // Cancellation check callback (aborts long calculations if true)
    std::function<bool()> cancellationCheck{nullptr};

    // Legacy/compatibility fields
    double stepdown{3.0};
    bool isRoughing{false};
};

using ReliefMachiningParams = Relief3DParams;

enum class RoughingStrategy {
    Offset,
    Raster
};

enum class RoughingProfilePass {
    None,
    First,
    Last
};

struct ZLevelRoughingParams {
    ReliefMachiningArea area{ReliefMachiningArea::WholeRelief};
    double areaOffset{0.0}; // mm offset around boundary

    // Strategy
    RoughingStrategy strategy{RoughingStrategy::Offset};
    PocketDirection cutDirection{PocketDirection::Climb};
    PocketStartPoint startPoint{PocketStartPoint::Inside};
    double rasterAngle{0.0}; // degrees (0 to 360)
    RoughingProfilePass profilePass{RoughingProfilePass::None};

    // Z Layers / Depths
    bool useModelLimits{true};
    double startZ{0.0};        // Surface / Start Z (mm)
    double lastZ{-5.0};        // Last Z layer (mm)
    double stepdown{3.0};      // Slice thickness Delta Z (mm)
    double machiningAllowance{0.5}; // Extra radial/axial stock offset protecting the relief (mm)
    double stepover{0.0};      // Stepover distance in mm (0 = use tool default)

    // Material Z Zero and positioning
    core::ZZeroPosition zZeroPosition{core::ZZeroPosition::Direct};
    double modelTopOffset{0.0};
    double modelBottomOffset{0.0};

    // Cancellation check callback (aborts long calculations if true)
    std::function<bool()> cancellationCheck{nullptr};

    // Ramping
    bool addRamping{false};
    double rampAngle{10.0};

    // Machine / Heights
    double safeZ{5.0};
    double homeX{0.0};
    double homeY{0.0};
    double homeZ{10.0};
    double tolerance{0.01};
    double feedRate{2400.0};
    double plungeRate{600.0};
    double spindleSpeed{18000.0};
    int toolNumber{1};

    // Origin alignment
    core::Point2D modelOriginOffset{0.0, 0.0};
};

enum class FeatureType {
    Positive,
    Negative,
    Centerline
};

enum class FeatureEdgeReference {
    TopEdge,
    BottomEdge
};

enum class FeaturePositiveBoundaryMode {
    ConstantAllowance,
    OuterVectorLimit
};

enum class FeatureCutMode {
    ProfileOnly,
    Roughing
};

enum class FeatureReliefProjection {
    DropTool,
    ProjectTool
};

struct FeatureMachiningParams {
    FeatureType featureType{FeatureType::Positive};
    double featureSize{2.0}; // Positive: Feature Height; Negative/Centerline: Feature Depth (>= 0)

    // Edge reference & corner sharpening (Positive & Negative)
    FeatureEdgeReference edgeReference{FeatureEdgeReference::TopEdge};
    bool sharpenTop{false};
    bool sharpenBase{false};

    // Positive boundary options
    double featureAllowance{5.0}; // Width around outer vector when ConstantAllowance is used
    bool clearInternalIslands{true};
    FeaturePositiveBoundaryMode positiveBoundaryMode{FeaturePositiveBoundaryMode::ConstantAllowance};

    // Cut mode (Positive & Negative)
    FeatureCutMode cutMode{FeatureCutMode::ProfileOnly};
    RoughingStrategy roughingStrategy{RoughingStrategy::Offset};
    double rasterAngle{0.0}; // degrees (0 to 360) for Roughing Raster
    double overcutDistance{0.0};
    double allowance{0.0}; // Radial/wall finishing stock allowance

    // Multiple Z Passes
    bool multipleZPasses{false};
    std::vector<double> zPassDepths; // Positive cumulative depths/heights from top down to featureSize

    // Relief projection & cutting options
    FeatureReliefProjection projectionMode{FeatureReliefProjection::DropTool};
    PocketDirection cutDirection{PocketDirection::Climb};
    bool stayDown{true};
    double tolerance{0.01};
    CutSequenceParams sequence;

    // Machine / Heights
    double safeZ{5.0};
    double homeX{0.0};
    double homeY{0.0};
    double homeZ{10.0};
    double feedRate{1800.0};
    double plungeRate{600.0};
    double spindleSpeed{18000.0};
    int toolNumber{1};
    double stepover{0.0}; // 0.0 = use tool default

    // Material Z Zero and positioning
    core::ZZeroPosition zZeroPosition{core::ZZeroPosition::Direct};
    double modelTopOffset{0.0};
    double modelBottomOffset{0.0};
    core::Point2D modelOriginOffset{0.0, 0.0};

    // Cancellation check callback
    std::function<bool()> cancellationCheck{nullptr};
};

struct RoundoverParams {
    ProfileSide side{ProfileSide::Outside}; // Outside or Inside only
    double topFillet{0.0};                  // Extra depth below radius/cutHeight for upper step (mm)
    double radialAllowance{0.0};            // Optional extra radial offset (mm)
    double startDepth{0.0};                 // Z top (0.0)
    double targetDepth{-6.35};              // Target Z (negative) when autoDepth == false
    bool   autoDepth{true};                 // Auto-calculate Z from -(cornerRadius + topFillet) or -(cutHeight + topFillet)
    double stepdown{0.0};                   // <= 0 or >= totalDepth => single pass; otherwise multi-pass Z stepping
    double safeZ{5.0};
    double homeX{0.0};
    double homeY{0.0};
    double homeZ{10.0};
    double feedRate{2000.0};
    double plungeRate{600.0};
    double spindleSpeed{18000.0};
    int    toolNumber{1};
    bool   climbCutting{true};
    bool   sharpCorners{false};
    double tolerance{0.01};
    double leadRadius{0.0};                 // <= 0 => auto safe exterior radius > outerToolRadius
    double leadOvercut{0.0};                // Optional overlap past start/end on closed contours (mm)
    CutSequenceParams sequence;
};

class CamEngine {
public:
    CamEngine() = default;
    ~CamEngine() = default;

    // Sequence optimization helper
    static std::vector<core::Polyline> sequenceContours(
        const std::vector<core::Polyline>& input,
        const CutSequenceParams& seqParams
    );

    // V-Carve analysis helpers
    static double calculateMaxInscribedWidth(
        const std::vector<core::Polyline>& vectors,
        double tolerance = 0.05
    );
    static double calculateVCarveMaxDepth(
        double maxWidth,
        double toolAngleDeg
    );

    // 1. 2D Profile Toolpath Generation
    static std::vector<postp::ToolpathPoint> generateProfileToolpath(
        const std::vector<core::Polyline>& vectors,
        const db::ToolDefinition& tool,
        const ProfileParams& params
    );

    // 2. 2D Pocket Toolpath Generation (with island avoidance)
    static std::vector<postp::ToolpathPoint> generatePocketToolpath(
        const std::vector<core::Polyline>& boundaries,
        const std::vector<core::Polyline>& islands,
        const db::ToolDefinition& tool,
        const PocketParams& params
    );
    static std::vector<postp::ToolpathPoint> generatePocketToolpath(
        const std::vector<core::Polyline>& boundaries,
        const db::ToolDefinition& tool,
        const PocketParams& params
    );

    // 3. 3D V-Carve Toolpath (with Corner Lift)
    static std::vector<postp::ToolpathPoint> generateVCarveToolpath(
        const std::vector<core::Polyline>& vectors,
        const db::ToolDefinition& tool,
        const VCarveParams& params
    );

    // 4. 3D Relief Machining (Drop-Cutter Raster/Spiral)
    static std::vector<postp::ToolpathPoint> generateReliefToolpath(
        const relief::HeightfieldMatrix& relief,
        const db::ToolDefinition& tool,
        const Relief3DParams& params,
        const std::vector<core::Polyline>& boundaryVectors = {}
    );

    // 5. 4-Axis Rotary Wrapping (Cartesian to Cylindrical A-Axis)
    static std::vector<postp::ToolpathPoint> wrapToRotaryAxis(
        const std::vector<postp::ToolpathPoint>& toolpath,
        double cylinderRadius,
        bool wrapAlongX = true // true = X is length, Y wraps to A; false = Y is length, X wraps to A
    );

    // 6. Volumetric Simulation on Heightfield
    static void simulateMaterialRemoval(
        relief::HeightfieldMatrix& stockMatrix,
        const std::vector<postp::ToolpathPoint>& toolpath,
        const db::ToolDefinition& tool
    );

    // 7. 2D Drilling Toolpath
    static bool isCircularPolyline(
        const core::Polyline& poly,
        double tolerance,
        core::Point2D& outCenter,
        double& outRadius
    );

    static std::vector<HoleTarget> extractHoles(
        const std::vector<core::Polyline>& vectors,
        const DrillingParams& params,
        const std::vector<postp::ToolpathPoint>& referencePlungePoints = {}
    );

    static void sequenceHoles(
        std::vector<HoleTarget>& holes,
        const CutSequenceParams& seqParams
    );

    static std::vector<postp::ToolpathPoint> generateDrillingToolpath(
        const std::vector<core::Polyline>& vectors,
        const db::ToolDefinition& tool,
        const DrillingParams& params,
        const std::vector<postp::ToolpathPoint>& referencePlungePoints = {}
    );

    // 8. 3D Z-Level Roughing (Horizontal Slices with Model Protection Allowance)
    static std::vector<postp::ToolpathPoint> generateZLevelRoughingToolpath(
        const relief::HeightfieldMatrix& relief,
        const db::ToolDefinition& tool,
        const ZLevelRoughingParams& params,
        const std::vector<core::Polyline>& boundaryVectors = {}
    );

    // 9. 3D Feature Machining (Positive / Negative / Centerline projected or dropped on relief)
    static std::vector<postp::ToolpathPoint> generateFeatureMachiningToolpath(
        const relief::HeightfieldMatrix& relief,
        const std::vector<core::Polyline>& vectors,
        const db::ToolDefinition& tool,
        const FeatureMachiningParams& params
    );

    // 10. Canonical Headless Toolpath Recalculation (from stored metadata + current document vectors/relief/bitmaps)
    static bool recalculateToolpath(
        Toolpath& tp,
        const std::vector<core::VectorLayer>& layers,
        const relief::HeightfieldMatrix* reliefHf,
        const core::StockMaterial& stock,
        const std::vector<Toolpath>* allToolpaths = nullptr,
        std::string* outError = nullptr,
        const std::vector<core::BitmapLayer>* bitmapLayers = nullptr,
        size_t activeBitmapIndex = 0
    );

    // 13. CNC Halftone (Dots & Linear Grooves / Sine Wave V-Bit)
    static std::vector<postp::ToolpathPoint> generateHalftoneToolpath(
        const core::BitmapLayer& bitmap,
        const std::vector<core::Polyline>& maskVectors,
        const db::ToolDefinition& tool,
        const geometry::HalftoneParams& params,
        double* outDeepestZ = nullptr
    );

    static nlohmann::json halftoneParamsToJson(const geometry::HalftoneParams& params);
    static geometry::HalftoneParams halftoneParamsFromJson(const nlohmann::json& j);

    // 11. 2D Edge Roundover / Custom Moulding Toolpath (offsets by tipDiameter/2, plunges clear with Arc Lead-In)
    static std::vector<postp::ToolpathPoint> generateRoundoverToolpath(
        const std::vector<core::Polyline>& vectors,
        const db::ToolDefinition& tool,
        const RoundoverParams& params,
        std::vector<std::string>* warningsOut = nullptr
    );

    // 12. Strict Right Half-Profile Extraction & Validation for Custom Form Tools (Y+ up, Y- down, X+ outward)
    static bool extractRightHalfProfile(
        const core::Polyline& poly,
        double tipDiameter,
        std::vector<db::FormProfileNode>& outNodes,
        double& outCutHeight,
        double& outOuterDiameter,
        std::string* outError = nullptr
    );
};

} // namespace degmill::cam

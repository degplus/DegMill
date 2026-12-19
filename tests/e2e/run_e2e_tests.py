#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 DegPlus
"""
DegMill E2E Test Suite Runner
Authoritative multi-tier test runner for 2.5D/3D CAD/CAM verification.
"""

import argparse
import json
import os
import sys
import time
import unittest

def run_suite(suite_dir: str, title: str, verbose: bool = False):
    print(f"\n\033[1;36m======================================================================\033[0m")
    print(f"\033[1;36m  RUNNING: {title}\033[0m")
    print(f"\033[1;36m======================================================================\033[0m")
    
    loader = unittest.TestLoader()
    suite = loader.discover(start_dir=suite_dir, pattern="test_*.py")
    
    stream = sys.stdout
    runner = unittest.TextTestRunner(stream=stream, verbosity=2 if verbose else 1)
    
    t0 = time.perf_counter()
    result = runner.run(suite)
    elapsed = time.perf_counter() - t0
    
    return {
        "title": title,
        "total": result.testsRun,
        "failures": len(result.failures),
        "errors": len(result.errors),
        "skipped": len(result.skipped),
        "passed": result.testsRun - len(result.failures) - len(result.errors) - len(result.skipped),
        "elapsed_sec": elapsed,
        "success": result.wasSuccessful()
    }

def main():
    parser = argparse.ArgumentParser(description="DegMill E2E Test Runner")
    parser.add_argument("--tier", choices=["1", "2", "3", "4", "all"], default="all", help="Select tier to execute")
    parser.add_argument("-v", "--verbose", action="store_true", help="Enable verbose test output")
    parser.add_argument("--json", dest="json_out", help="Path to write JSON test report")
    args = parser.parse_args()

    base_dir = os.path.dirname(os.path.abspath(__file__))
    
    tier_map = {
        "1": (os.path.join(base_dir, "tier1_features"), "Tier 1: Feature Coverage (R1-R5)"),
        "2": (os.path.join(base_dir, "tier2_boundaries"), "Tier 2: Boundary & Corner Cases"),
        "3": (os.path.join(base_dir, "tier3_combinations"), "Tier 3: Cross-Feature Integration Pipelines"),
        "4": (os.path.join(base_dir, "tier4_real_world"), "Tier 4: Real-World Application Scenarios")
    }

    tiers_to_run = ["1", "2", "3", "4"] if args.tier == "all" else [args.tier]
    
    start_total_time = time.perf_counter()
    results = []
    overall_success = True

    for t in tiers_to_run:
        tdir, ttitle = tier_map[t]
        res = run_suite(tdir, ttitle, verbose=args.verbose)
        results.append(res)
        if not res["success"]:
            overall_success = False

    total_time = time.perf_counter() - start_total_time
    total_tests = sum(r["total"] for r in results)
    total_passed = sum(r["passed"] for r in results)
    total_failed = sum(r["failures"] for r in results)
    total_errors = sum(r["errors"] for r in results)

    # Print Summary Table
    print("\n\033[1;35m======================================================================\033[0m")
    print("\033[1;35m  E2E TEST SUITE EXECUTION SUMMARY                                    \033[0m")
    print("\033[1;35m======================================================================\033[0m")
    print(f"{'Tier / Test Suite':<50} | {'Passed':<8} | {'Failed':<8} | {'Time (s)':<8}")
    print("-" * 80)
    for r in results:
        status_color = "\033[32m" if r["success"] else "\033[31m"
        print(f"{r['title']:<50} | {status_color}{r['passed']}/{r['total']:<6}\033[0m | {r['failures'] + r['errors']:<8} | {r['elapsed_sec']:.3f}s")
    print("-" * 80)
    
    if overall_success:
        print(f"\033[1;32mOVERALL STATUS: SUCCESS (All {total_tests} tests passed across {len(results)} tiers in {total_time:.3f}s)\033[0m\n")
    else:
        print(f"\033[1;31mOVERALL STATUS: FAILURE ({total_failed} failures, {total_errors} errors out of {total_tests} tests)\033[0m\n")

    if args.json_out:
        report_data = {
            "timestamp_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
            "overall_success": overall_success,
            "total_tests": total_tests,
            "total_passed": total_passed,
            "total_failed": total_failed,
            "total_errors": total_errors,
            "total_time_sec": total_time,
            "tiers": results
        }
        with open(args.json_out, "w") as f:
            json.dump(report_data, f, indent=2)
        print(f"Saved JSON report to: {args.json_out}")

    sys.exit(0 if overall_success else 1)

if __name__ == "__main__":
    main()

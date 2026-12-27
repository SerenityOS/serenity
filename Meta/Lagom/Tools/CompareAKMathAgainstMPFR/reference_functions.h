/*
 * Copyright (c) 2026, Lucas Chollet <lucas.chollet@serenityos.org>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 */

#pragma once

namespace CORE_MATH {

void set_exponent_limits();

double exp(double x);
double log(double x);

double lgamma(double x);
double tgamma(double x);

double cosh(double x);
double sinh(double x);
double tanh(double x);

double rint(double x);
double round(double x);

}

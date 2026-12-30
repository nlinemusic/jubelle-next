# REF-001 / E16: Linear least squares (straight-line fit and general linear fit)

## Summary
A least-squares fit chooses parameters that minimise the sum of squared differences between observed values and a model linear in its parameters. For a straight line y = a + b·x, the parameters follow from the sums of x, y, x², x·y and the count n: the slope is (n·Σxy − Σx·Σy) / (n·Σx² − (Σx)²) and the intercept is (Σy − b·Σx)/n, or equivalently from deviations about the means. For a general linear model, the parameters solve the normal equations (AᵀA)p = Aᵀy, or, more stably, a QR or singular-value decomposition of A.

## Defining operations (X2)
- *(E16-D1 moved to E16-O7 by A-REFSET-002, REF-002: the free copies opened do not state the closed-form slope and intercept in readable text; see VERIFY-1.)*
- **E16-D2 General linear:** forming the design matrix and solving the least-squares problem by normal equations, QR or SVD. Which solver is used is X2 only if the quoted text names it. Golub and Van Loan §5.3; Numerical Recipes §15.4. Status: `citable` (REF-002).
- **E16-D3 Weighted:** weights multiplying each squared residual, only when the quoted text asks for a weighted fit. Status: `citable` (REF-002).

## Optional choices (always counted)
- **E16-O1** Raw sums versus centred sums (two-pass) versus a running (Welford-style) update.
- **E16-O2** Handling of n < 2, zero variance in x (vertical data), singular matrices: returned values, flags, tolerance and its value, error mechanism.
- **E16-O3** Additional outputs (correlation, r², standard errors, residuals).
- **E16-O4** Names (`sx`, `sy`, `sxx`, `sxy`, `slope`, `intercept`, `fitLine`, `LinearFit`) and result layout.
- **E16-O5** Accumulator type (float, double, long double, compensated summation).
- **E16-O6** Helper boundaries (a sums struct, a separate solve routine) and the order in which sums are accumulated.
- **E16-O7** *(was E16-D1; moved by A-REFSET-002, REF-002)* Straight line: accumulating the sums (or the centred sums Σ(x − x̄)², Σ(x − x̄)(y − ȳ)), then the closed-form slope and intercept, the intercept from the slope. Counted: no verified free source.

## Citations
- W. H. Press, S. A. Teukolsky, W. T. Vetterling, B. P. Flannery, *Numerical Recipes: The Art of Scientific Computing*, 3rd ed., Cambridge University Press, 2007, §15.2 "Fitting Data to a Straight Line", §15.4 "General Linear Least Squares". [verify citation] paid-only (OD-930: not relied on)
- G. H. Golub, C. F. Van Loan, *Matrix Computations*, 4th ed., Johns Hopkins University Press, 2013, ch. 5 (§5.3 the full-rank least squares problem). [verify citation] paid-only (OD-930: not relied on)
- B. P. Welford, "Note on a method for calculating corrected sums of squares and products", *Technometrics* 4(3):419–420, 1962.
- *(added by R-REFSET-001, OD-930)* NIST/SEMATECH, *e-Handbook of Statistical Methods*, §4.1.4.1 "Linear Least Squares Regression" and §4.1.4.3 "Weighted Least Squares Regression", https://www.itl.nist.gov/div898/handbook/pmd/section1/pmd14.htm [verify citation] (A-REFSET-002: §4.1.4.1 and §4.1.4.3 opened; they give no straight-line formulas, no design matrix and no explicit weighted residual sum; not relied on; see VERIFY-1)
- *(added by A-REFSET-002, REF-002)* Wikipedia, "Linear least squares", public web page, copy as served 29 Dec 2026 (stored copy of 30 Nov 2026), https://en.wikipedia.org/wiki/Linear_least_squares , passages on the design matrix, the normal equations and orthogonal decomposition methods, and on weighted least squares (a weighted sum of squared residuals). [verified] (R-REFSET-002-check2, 30 Dec 2026; see VERIFY-2) for E16-D2 and E16-D3 (A-REFSET-002, 29 Dec 2026; see VERIFY-1)

# HumanGeom stature and BMI distributions

`HumanGeom` turns a stature percentile and a BMI percentile into a stature and a BMI, and back, for a man or a
woman.  This directory holds the data those four distributions come from and the program that makes them.

## Files

| File | Role |
| ---- | ---- |
| `data/DEMO_I.xpt`, `data/BMX_I.xpt` | NHANES 2015-2016 public-use files: demographics, and body measures. |
| `data/DEMO_J.xpt`, `data/BMX_J.xpt` | NHANES 2017-2018 public-use files: demographics, and body measures. |
| `human_ecdf.py` | The program.  Checks the data, fits the distributions, writes the two files below. |
| `../HumanECDFData.h` | **Generated.**  The four fitted distributions, compiled into `HumanGeom.cpp`.  Do not edit by hand. |
| `nhanes_2015_2018_percentiles.csv` | **Generated.**  The survey's weighted percentiles, their standard errors, and the fitted values. |
| `tests/test_generated.py` | Checks that `../HumanECDFData.h` was made from the files here as they are. |

## The data

The National Health and Nutrition Examination Survey (NHANES) of the National Center for Health Statistics (NCHS)
measures a sample of the civilian, non-institutionalized population of the United States, weighted to represent it.
Stature and body mass are measured in its mobile examination centers, not reported by the people examined.

`human_ecdf.py` takes, from the 2015-2016 and 2017-2018 cycles pooled:

- adults aged 20 and over (`RIDAGEYR`) with an examination weight (`WTMEC2YR` > 0);
- the weight of the four-year sample, half of each two-year examination weight, as the NHANES analytic guidelines
  direct for two pooled cycles;
- stature (`BMXHT`) of everyone measured, and BMI (`BMXBMI`) of everyone measured but pregnant women
  (`RIDEXPRG` = 1), separately for men and women (`RIAGENDR`).

These are the rules of the NCHS reference tables for the same data, and the program checks that its sample and its
weighted percentiles reproduce all 36 of their adult values (the 5th to 95th percentiles of stature and BMI, men and
women; Tables 9, 11, 14 and 15 of Fryar et al., below), to the 0.1 published.  The samples are 5092 men and 5510
women for stature, and 5076 men and 5381 women for BMI.

## The distributions

Each distribution is a sinh-arcsinh distribution (Jones and Pewsey, below), fitted to stature in mm, and to the
logarithm of BMI, by maximum likelihood with the survey weights:

    x = mu + sigma * sinh( ( asinh( z ) + epsilon ) / delta ),    z = Phi^-1( p )
    p = Phi( sinh( delta * asinh( ( x - mu ) / sigma ) - epsilon ) )

`mu` and `sigma` place and scale it, `epsilon` skews it and `delta` sets the weight of its tails; with `epsilon` = 0
and `delta` = 1 it is the normal distribution.  Both directions are in closed form, so `HumanGeom` evaluates a
percentile and inverts a value exactly, with a smooth, strictly increasing curve and no table to interpolate.

Four parameters follow the data closely.  The program compares the fitted distribution with the survey's weighted
percentiles, with the survey's standard errors (the delete-one-PSU jackknife over the masked variance units
`SDMVSTRA` and `SDMVPSU`), and fails if the fit leaves three standard errors anywhere from the 0.5th to the 99.5th
percentile.  It stays within two.  Simpler distributions do not: a normal distribution of stature misses men's 1st
percentile by 0.9 cm, about five standard errors, and a lognormal distribution of BMI misses women's 1st percentile by
1.6, about fifteen, because even the logarithm of BMI is skewed.

`HumanGeom` offers the 0.5th to 99.5th percentiles, and limits stature and BMI to them unless its Percentiles
switch (`UsePctFlag`) is off.  The survey has about 25 men and 25 women beyond each of those, too few to pin the
distribution down further out, or to estimate their standard errors: `nhanes_2015_2018_percentiles.csv` shows the 0.25th and 99.75th percentiles for comparison, but the jackknife
standard errors there are too small to trust.

Among these adults stature and BMI are nearly independent (weighted correlation 0.07 for men, -0.04 for women), so
`HumanGeom` takes the two percentiles separately.

## Regenerating

```
python3 human_ecdf.py --check    # checks and reports only
python3 human_ecdf.py            # checks, then writes ../HumanECDFData.h and the table
```

The program needs NumPy, SciPy and pandas (pandas reads the SAS transport files).  It refuses data files whose
SHA-256 differs from the ones it was written for.  For a later NHANES cycle, put its DEMO and BMX files in `data/`,
change `DATA_FILES`, the cycles in `load()` and the published values in `PUBLISHED`, and regenerate.  Then rebuild
OpenVSP, and update the values that `src/test/py/tests/test_HumanECDF.py`, `test_HumanFixes.py`,
`src/help/figure_src/human/verify.py` and `src/help/Human.md` quote, and the figures of `Human.md`
(`human_figs.py stature bmi`).

## Tests

```
python3 -m pytest tests
```

checks that the header is current: it records the SHA-1 of each data file and of `human_ecdf.py`, so a header left
stale after either changed fails.

## References

- Fryar, C. D., Carroll, M. D., Gu, Q., Afful, J. and Ogden, C. L., "Anthropometric Reference Data for Children and
  Adults: United States, 2015-2018," Vital and Health Statistics, Series 3, No. 46, National Center for Health
  Statistics, 2021.  <https://www.cdc.gov/nchs/data/series/sr_03/sr03-046-508.pdf>
- Centers for Disease Control and Prevention, National Center for Health Statistics, "National Health and Nutrition
  Examination Survey Data, 2015-2016 and 2017-2018," U.S. Department of Health and Human Services, Hyattsville, MD.
  <https://wwwn.cdc.gov/nchs/nhanes/>
- Jones, M. C. and Pewsey, A., "Sinh-arcsinh Distributions," Biometrika, Vol. 96, No. 4, 2009, pp. 761-780.
  doi:10.1093/biomet/asp053

## The NHANES data files

The four files in `data/` are NHANES public-use data files, unmodified, as downloaded on 2026-12-04 from

- <https://wwwn.cdc.gov/Nchs/Data/Nhanes/Public/2015/DataFiles/DEMO_I.xpt> and `BMX_I.xpt`
- <https://wwwn.cdc.gov/Nchs/Data/Nhanes/Public/2017/DataFiles/DEMO_J.xpt> and `BMX_J.xpt`

They are SAS transport (XPORT version 5) files.  Source: CDC, National Center for Health Statistics.  They are
available from the NCHS NHANES web site at no charge, which is where to get them, and their documentation, for any
other use.  Their inclusion here does not imply endorsement of OpenVSP by CDC, NCHS or the U.S. Government.

Anyone who uses these files agrees to the NCHS Data User Agreement
(<https://www.cdc.gov/nchs/data_access/restrictions.htm>): to use the data for statistical reporting and analysis
only; to make no attempt to learn the identity of any person included in the data; not to link the data with
individually identifiable data from other NCHS or non-NCHS data sets; and not to engage in any effort to assess the
disclosure methods applied to protect individuals.


# Changelog

## Version 1.5 (2026-12-19)

- GIF loading now uses EasyGifReader
- The repeat modifier now causes all GIF files to repeat indefinitely
- Exported GIF files now have the loop extension at the beginning of the file, improving compatibility
- Exported frames are now written progressively, reducing memory usage
- Cancelled or failed exports no longer leave an incomplete file behind
- Fixed infinite loop when loading GIF files with zero frame delays
- Fixed seeking backwards in time and long time jumps in loaded GIF files
- Fixed accumulating frame timing errors in exported GIF files and frame rates above 200 FPS
- Project files updated to Visual Studio 2022
- Updated to GIFLIB 6.1.3 and libimagequant 2.18.0

## Version 1.4 (2021-10-03)

- Fixed issues with transparency in exported GIF files
- Improved compatibility with partial frames and disposal modes in input GIF files

## Version 1.3 (2021-01-29)

- Added Mac OS version

## Version 1.2 (2020-10-04)

- Added support for Unicode characters in filenames
- Fixed export of non-repeating GIF files
- Added expression parameter support for GIF export (not available in Shadron 1.4.0 and earlier)
- Added support for export of non-animated GIFs
- Minor internal fixes

## Version 1.1 (2018-09-08)

- Added 64-bit version

## Version 1.0a (2017-07-15)

- Fixed an issue that sometimes caused GIF exports to fail

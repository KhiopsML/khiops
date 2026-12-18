// Copyright (c) 2023-2026 Orange. All rights reserved.
// This software is distributed under the BSD 3-Clause-clear License, the text of which is available
// at https://spdx.org/licenses/BSD-3-Clause-Clear.html or see the "LICENSE" file for more details.

import com.sun.jna.Library;
import com.sun.jna.Memory;

/**
 * JNA interface to the Khiops Native Interface, for deploying a Khiops dictionary on records.
 * The native library is not thread-safe: calls must not run concurrently, even for different streams.
 *
 * <p>Records and headers contain fields separated by the character supplied when opening the stream.
 * A single-table stream is ready for recoding as soon as it is opened. For a multi-table stream, set
 * the secondary headers and external tables, then finish opening the stream before recoding records.
 *
 * <p>Multi-table data paths identify table variables, separated by {@code /} for nested tables.
 * Names containing a slash or backquote must be enclosed in backquotes, with internal backquotes doubled.
 * An external table is identified by its root dictionary and, for a secondary external table, its data path.
 *
 * <p>Except for the version and memory accessors, methods return {@link #OK} or a positive stream
 * handle on success, and a negative error code on failure. Error codes have the following meanings:
 * <pre>
 *  -1  Another KNI function is running
 *  -2  Invalid dictionary file name
 *  -3  Dictionary file does not exist
 *  -4  Invalid dictionary file format
 *  -5  Invalid dictionary name
 *  -6  Dictionary not found in the file
 *  -7  Too many open streams
 *  -8  Invalid stream header
 *  -9  Invalid field separator
 * -10  Invalid stream handle
 * -11  Stream already open
 * -12  Stream not open
 * -13  Invalid input record
 * -14  Error reading input record
 * -15  Invalid or insufficient output buffer
 * -16  Missing secondary table header
 * -17  Missing external table
 * -18  Invalid external table data root
 * -19  Invalid data path
 * -20  Invalid external table file
 * -21  Error loading external tables
 * -22  Memory limit exceeded
 * -23  Error opening stream
 * -24  Multi-table stream opening not finished
 * -25  Invalid log file
 * </pre>
 */
public interface KNI extends Library
{

        /** Native library name on 64-bit Windows. */
        public final static String LIBRARY_WINDOWS_NAME_64 = "KhiopsNativeInterface.dll";

        /** Native library name on Linux. */
        public final static String LIBRARY_LINUX_NAME = "libKhiopsNativeInterface.so";

        /** Native library name on macOS. */
        public final static String LIBRARY_MACOS_NAME = "libKhiopsNativeInterface.dylib";

        /**
         * Returns the major and minor version of the native library.
         *
         * @return the version encoded as {@code 10 * major + minor}, for example 110 for version 11.0
         */
        int KNIGetVersion();

        /**
         * Opens a single-table stream or creates a multi-table stream to be configured before opening.
         * On failure, the stream is closed.
         *
         * @param dictionaryFileName path to the Khiops dictionary file
         * @param dictionaryName name of the dictionary in the file
         * @param streamHeaderLine field names for the main input table, consistent with the dictionary
         * @param fieldSeparator field separator, such as a tab or comma; newline and NUL are not allowed
         * @return a positive stream handle on success, or a negative error code
         */
        int KNIOpenStream(String dictionaryFileName,
                          String dictionaryName,
                          String streamHeaderLine,
                          char fieldSeparator);

        /**
         * Closes a stream, releases its resources, and invalidates its handle.
         *
         * @param hStream stream handle returned by {@link #KNIOpenStream}
         * @return {@link #OK} on success, or a negative error code
         */
        int KNICloseStream(int hStream);

        /**
         * Recodes a main input record using the stream dictionary. For a multi-table stream, supply all
         * secondary records first; recoding resets their context for the next main record.
         *
         * @param hStream handle of an open stream
         * @param sStreamInputRecord main input record
         * @param sStreamOutputRecord caller-allocated native memory for the null-terminated output record
         * @param nOutputMaxLength size of the output buffer in bytes, including space for the terminating NUL;
         *                         it must not exceed the allocated memory size
         * @return {@link #OK} on success, or a negative error code
         */
        int KNIRecodeStreamRecord(int hStream,
                                  String sStreamInputRecord,
                                  Memory sStreamOutputRecord,
                                  int nOutputMaxLength);

        /**
         * Sets the header for a secondary table. Call once for each secondary table after creating a
         * multi-table stream and before finishing its opening.
         *
         * @param hStream handle of the multi-table stream
         * @param sDataPath data path identifying the secondary table
         * @param sStreamSecondaryHeaderLine field names for the secondary table
         * @return {@link #OK} on success, or a negative error code
         */
        int KNISetSecondaryHeaderLine(int hStream, String sDataPath, String sStreamSecondaryHeaderLine);

        /**
         * Sets the input file for an external table. Call once for each external table after creating a
         * multi-table stream and before finishing its opening.
         *
         * @param hStream handle of the multi-table stream
         * @param sDataRoot name of the external table's root dictionary
         * @param sDataPath data path for a secondary external table, or an empty string for the root table
         * @param sDataTableFileName path to the external table data file
         * @return {@link #OK} on success, or a negative error code
         */
        int KNISetExternalTable(int hStream, String sDataRoot, String sDataPath, String sDataTableFileName);

        /**
         * Finishes opening a multi-table stream after all secondary headers and external tables are set.
         * If opening the configured stream fails, the stream is closed.
         *
         * @param hStream handle of the configured multi-table stream
         * @return {@link #OK} on success, or a negative error code
         */
        int KNIFinishOpeningStream(int hStream);

        /**
         * Supplies one secondary record for the next main record to be recoded. Supply all related
         * secondary records, in any order, before recoding the main record.
         *
         * @param hStream handle of an open multi-table stream
         * @param sDataPath data path identifying the secondary table
         * @param sStreamSecondaryInputRecord secondary input record
         * @return {@link #OK} on success, or a negative error code
         */
        int KNISetSecondaryInputRecord(int hStream, String sDataPath, String sStreamSecondaryInputRecord);

        /**
         * Returns the memory limit that will be used for the next stream opening.
         *
         * @return the maximum memory per stream in MB; the default is 100 MB
         */
        int KNIGetStreamMaxMemory();

        /**
         * Sets the memory limit for the next stream opening. The limit covers stream setup and recoding,
         * and is normally adjusted to at least 100 MB and at most available RAM after the system reserve.
         *
         * @param nMaxMo requested maximum memory per stream in MB
         * @return the accepted memory limit in MB
         */
        int KNISetStreamMaxMemory(int nMaxMo);

        /**
         * Sets the file used to log errors from KNI calls. Logging is disabled by default; an empty
         * file name disables it again. The file name can be changed between calls.
         *
         * @param sLogFileName log file path, or an empty string to disable logging
         * @return {@link #OK} on success, or a negative error code
         */
        int KNISetLogFileName(String sLogFileName);

        /** Success status returned by operations that do not return a stream handle. */
        public final static int OK = 0;
}

#! /usr/bin/env python3
#
# Copyright 2026 The ANGLE Project Authors. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
#
'''
Script that detects interleaved attributes in existing traces, gathers
data, and, if requested, updates the client array attribute indices,
offsets and the helper API (UpdateClientArrayPointer()) to update the
data for those attributes prior to draw, allowing the retracing script
to preserve the interleaved aspect of the said attributes.
'''

import os
import glob
import argparse
import shutil
import zlib
import pathlib
import struct
import stat
import io
import json
import sys

from collections import OrderedDict
from pathlib import Path

SCRIPT_DIR = str(pathlib.Path(__file__).resolve().parent)


def _is_match_with_offset(bytearr1, bytearr2, offset):
    """
  Compares two byte arrays, with one of them truncated from
  the beginning from a certain offset.

  * If the offset is positive, Array 1 is truncated.
  * If it is negative, Array 2 is truncated.

  Then it returns whether the remaining data matches.
  """
    comp1 = bytearr1 if offset <= 0 else bytearr1[offset:]
    comp2 = bytearr2 if offset >= 0 else bytearr2[-offset:]

    min_len = min(len(comp1), len(comp2))

    for i in range(min_len):
        if comp1[i] != comp2[i]:
            return False

    return True


def find_offset(bytearr1, bytearr2):
    """
  Determines whether two byte arrays have an offset to one another
  in terms of bytes.
  * If Array 2 is ahead of Array 1, the returned offset is positive.
    * Example:       #1 ZZABCDEF
                     #2 ABCDEFZZ
  * If Array 2 is behind Array 1, the returned offset is negative.
    * Example:       #1 ABCDEFZZ
                     #2 ZZABCDEF
  * If the two arrays do not match in any offset, None is returned.
  """
    if _is_match_with_offset(bytearr1, bytearr2, 0):
        return 0

    # To prevent false positives (e.g., they intertwine only at the last element or two), the range will be limited to half the length of the arrays.
    min_len = int(min(len(bytearr1) / 2, len(bytearr2) / 2))

    for i in range(min_len):
        if _is_match_with_offset(bytearr1, bytearr2, i):
            return i
        if _is_match_with_offset(bytearr1, bytearr2, -i):
            return -i

    return None


def decompress_trace_binary(trace_dir, is_verbose=False):
    """
  Decompress the trace binary file (*.angledata.gz).
  * If there is a binary metadata entry in the JSON file in the trace folder,
    it is used to determine the block offsets and sizes for the decompression
    of each block.
  * If there is no binary metadata entry, the binary is decompressed with the
    values given below.

  In the end, a single decompressed byte array is returned.
  """
    index_offset = 0
    block_count = 1
    block_size = 256 * 1024 * 1024
    should_extract_block_info = False

    WBITS = 31

    trace_name = os.path.basename(trace_dir)

    new_compressed_file = os.path.join(trace_dir, trace_name + '.angledata.gz')
    new_json_file = os.path.join(trace_dir, trace_name + '.json')

    gzdata = bytearray()

    with open(new_json_file, 'r') as json_file:
        json_data = json.loads(json_file.read())
        if 'BinaryMetadata' not in json_data:
            if is_verbose:
                print('Binary metadata does not exist; will load the entire binary file')
        else:
            if is_verbose:
                print('Binary metadata found: {}'.format(json_data['BinaryMetadata']))
            index_offset = int(json_data['BinaryMetadata']['IndexOffset'])
            block_count = int(json_data['BinaryMetadata']['BlockCount'])
            block_size = int(json_data['BinaryMetadata']['BlockSize'])
            should_extract_block_info = True

    with open(new_compressed_file, 'rb') as compressed_file:
        if should_extract_block_info:
            compressed_file.seek(index_offset)
            # Size of FileBlockInfo is 24 bytes
            file_block_info_size = 24
            block_info = compressed_file.read(block_count * file_block_info_size)

            for index in range(0, block_count):
                f_o, d_o, d_s = struct.unpack(
                    '<QQQ',
                    block_info[index * file_block_info_size:(index + 1) * file_block_info_size])

                compressed_file.seek(f_o)
                try:
                    decomp_block = zlib.decompress(compressed_file.read(), WBITS)
                    gzdata.extend(decomp_block[0:d_s])
                    if is_verbose:
                        print(
                            'Successfully decompressed block {}/{} | Size: {} | Uncompressed size: {}'
                            .format(index + 1, block_count, len(decomp_block), len(gzdata)))

                except Exception as e:
                    if is_verbose:
                        print('Decompression failed: {}'.format(e))
                    return bytearray()

        else:
            compressed_file.seek(0)
            try:
                decomp_block = zlib.decompress(compressed_file.read(), WBITS)
                gzdata.extend(decomp_block)
                if is_verbose:
                    print(
                        'Successfully decompressed data | Size: {} | Uncompressed size: {}'.format(
                            len(decomp_block), len(gzdata)))
                block_size = len(gzdata)
            except Exception as e:
                if is_verbose:
                    print('Decompression failed: {}'.format(e))
                return bytearray()

    return gzdata


def extract_ucap_call_args(ucap_function_call):
    """
  UpdateClientArrayPointer() takes three args:
  * Attribute index
  * Start offset
  * Size
  """
    func_args_list = ucap_function_call.strip()[len('UpdateClientArrayPointer') + 1:-1].split(',')
    assert len(func_args_list) == 3  # Attribute index, start offset, size

    attrib_index = int(func_args_list[0].strip())
    start_offset = None
    size = int(func_args_list[2].strip()[:-1])

    start_offset_str = func_args_list[1].strip()
    if 'gBinaryData' in start_offset_str:
        findstart = start_offset_str.find('gBinaryData') + len('gBinaryData')
        assert start_offset_str[findstart] == '['
        findend = start_offset_str[findstart:].find(']')
        start_offset = int(start_offset_str[findstart + 1:findstart + findend])

    if 'GetBinaryData' in start_offset_str:
        findstart = start_offset_str.find('GetBinaryData') + len('GetBinaryData')
        assert start_offset_str[findstart] == '('
        findend = start_offset_str[findstart:].find(')')
        start_offset = int(start_offset_str[findstart + 1:findstart + findend])

    assert start_offset is not None

    return attrib_index, start_offset, size


def find_merged_indices_and_offsets(gzdata, ucap_info):
    """
  Based on the extracted UpdateClientArrayPointer(), extract the corresponding data
  from the trace binary and compare them to determine whether they are interleaved.
  Then return the merge indices and the offsets for each attribute index.
  """
    merged_idx = dict()
    merged_offsets = dict()

    # Initialize all attributes as unmerged (same index, offset 0)
    for attr_index, _ in ucap_info.items():
        merged_idx[attr_index] = attr_index
        merged_offsets[attr_index] = 0

    for attr_index_1, attr_data_1 in ucap_info.items():
        if merged_idx[attr_index_1] != attr_index_1:
            # This means that this attribute is already found to be part of another merge group. So this can be skipped.
            continue
        for attr_index_2, attr_data_2 in ucap_info.items():
            if attr_index_1 >= attr_index_2:
                # To avoid duplicate comparisons or self-comparisons
                continue

            if merged_idx[attr_index_2] != attr_index_2:
                # This means that this attribute is already found to be part of another merge group. So this can be skipped.
                continue

            # We should make a merge index list and an offset list, so we know what the range of the merged memory space would be.
            start_offset_1, size_1 = attr_data_1['start_offset'], attr_data_1['size']
            start_offset_2, size_2 = attr_data_2['start_offset'], attr_data_2['size']
            data_range_1 = gzdata[start_offset_1:start_offset_1 + size_1]
            data_range_2 = gzdata[start_offset_2:start_offset_2 + size_2]
            offset = find_offset(data_range_1, data_range_2)
            if offset is not None:
                merged_idx[attr_index_2] = merged_idx[attr_index_1]
                merged_offsets[attr_index_2] = offset + merged_offsets[attr_index_1]

    return merged_idx, merged_offsets


def collect_merged_attribs_per_merged_index(merged_idx):
    """
  Per merge index, it shows which attributes have been merged into it.
  """
    merged_lists = dict()

    for attr_index, merged_index in merged_idx.items():
        if merged_index not in merged_lists:
            merged_lists[merged_index] = set()
        merged_lists[merged_index].update({attr_index})

    return merged_lists


def normalize_offsets_and_update_merged_indices_if_needed(merged_lists, merged_idx,
                                                          merged_offsets):
    """
  We want the offsets to be non-negative and at least one of them should be 0 per merge group.
  If that was not the case, we should switch the merge groups in a way that the merged index used
  is the one with the 0 offset and the other indices merged into it have non-negative offsets.
  """
    merged_global_offsets = dict()  # Per merge group, to prevent offsets from becoming negative

    merged_index_to_switch = [
    ]  # In case the offsets were updates, the merged index should become the one with the offset 0
    for merged_index, merged_list in merged_lists.items():
        # Find minimum offset per merge group, and level them all to 0 and above.
        min_offset = min([merged_offsets[i] for i in merged_list])
        merged_global_offsets[merged_index] = min_offset

        if merged_global_offsets[merged_index] != 0:
            new_merged_index = merged_index
            for i in merged_list:
                merged_offsets[i] -= merged_global_offsets[merged_index]
                if merged_offsets[i] == 0 and new_merged_index == merged_index:
                    new_merged_index = i
            if new_merged_index != merged_index:
                merged_index_to_switch.append((merged_index, new_merged_index))

    for merged_index, new_merged_index in merged_index_to_switch:
        merged_lists[new_merged_index] = merged_lists[merged_index]
        del merged_lists[merged_index]
        for i in merged_list:
            merged_idx[i] = new_merged_index


def get_merged_attribute_data(gzdata, ucap_info):
    """
  Returns the following data:
  * Merged index: Maps each client attribute to the index it is merged to
  * Merged offset: Maps each client attribute to the offset it has in the merged attribute
  * Merged lists: Maps a merged index to the list of client attributes that merged to it.
  """
    merged_idx = dict()
    merged_offsets = dict()
    merged_lists = dict()

    merged_idx, merged_offsets = find_merged_indices_and_offsets(gzdata, ucap_info)
    merged_lists = collect_merged_attribs_per_merged_index(merged_idx)
    normalize_offsets_and_update_merged_indices_if_needed(merged_lists, merged_idx, merged_offsets)

    return merged_idx, merged_offsets, merged_lists


def get_client_array_index_and_offset(func_call_line):
    """
  Get the client array index (the index of gClientArrays[]) and the offset
  in front of it (if any).
  """
    findstart = func_call_line.find('gClientArrays') + len('gClientArrays')
    assert func_call_line[findstart] == '['
    findend = func_call_line[findstart:].find(']')
    client_array_index = int(func_call_line[findstart + 1:findstart + findend])

    # Detect offset if existing (it is expected to be positive if there)
    client_array_offset = 0
    find_start_offset = findstart + findend + 1
    offset_search_window = func_call_line[find_start_offset + 1:]
    if '+' in offset_search_window:
        find_start_offset = offset_search_window.find('+')
        find_end_offset = offset_search_window.find(')')
        client_array_offset = int(offset_search_window[find_start_offset + 1:find_start_offset +
                                                       find_end_offset].strip())

    return client_array_index, client_array_offset


def apply_change_list_to_trace_files(trace_dir, change_list, is_verbose=False):
    """
  Apply the change list to the trace code. The list includes the new lines that should
  be written to specific lines of each file based on the interleaving analysis.
  """
    trace_files = sorted(glob.glob(os.path.join(trace_dir, '*'), recursive=False))
    for trace_file_num, trace_file in enumerate(trace_files):
        if '.cpp' not in trace_file and '.h' not in trace_file:
            continue

        trace_file_basename = os.path.basename(trace_file)
        if is_verbose:
            progress_log = 'Processing file {} ({}/{})'.format(trace_file_basename,
                                                               trace_file_num + 1,
                                                               len(trace_files))
            if len(progress_log) < shutil.get_terminal_size().columns:
                print(progress_log.ljust(shutil.get_terminal_size().columns), end='\r')
        with open(trace_file, 'r', encoding='utf-8', errors='ignore') as f:
            filedata = f.readlines()

        for change in change_list[trace_file_num]:
            assert change['file_num'] == trace_file_num
            filedata[change['line_num']] = change['new_line']

        with open(trace_file, 'w', encoding='utf-8', errors='ignore') as fnew:
            fnew.writelines(filedata)


def get_updated_max_client_attrib_size_change(size_change, new_size):
    """
  This function receives a pending change regarding the maximum client
  array size, which is used to initialize gClientArrays[]. It will then
  update the size to reflect the new required size for the attributes.
  """
    line = size_change['new_line']
    assert 'InitializeReplay' in line

    temp_elems = line.split(',')  # Element 1 should be changed
    temp_elems[1] = str(new_size)
    size_change['new_line'] = ', '.join(temp_elems)
    return size_change


def analyze_trace_for_interleaved_attributes(trace_dir, apply_changes=False, is_verbose=False):
    """
  This is for the dry-run test, where we simply check the memory content for the UCAP
  calls in the trace files and determine whether they are interleaved (merged) or
  separate. Then it returns the stats for the analysis.

  This function analyzes the code in order to determine if the current client attribute
  data intersect and were meant to be interleaved.

  * If apply_changes is disabled, the test will check the ranges from the compressed
    data (from UpdateClientArrayPointer()) without changing the code.

    * However, it would still return the changes that would have been made if it was enabled.
      This allows the user to apply the changes later.

  * If apply_changes is enabled, the test will also apply the changes in this function.
  """
    if is_verbose:
        print('Updating code...')
    trace_files = sorted(glob.glob(os.path.join(trace_dir, '*'), recursive=False))

    # Output stats
    output_stats = dict()
    output_stats['TotalGroupCount'] = 0
    output_stats['FullyMergedGroupCount'] = 0
    output_stats['PartiallyMergedGroupCount'] = 0
    output_stats['UnmergedGroupCount'] = 0
    output_stats['OneMemberGroupCount'] = 0
    output_stats['TotalUCAPCalls'] = 0
    output_stats['MaxClientArraySize'] = 0
    output_stats['ExistingNonZeroOffsetForClientArray'] = 0

    # List of changes to be applied when the processing ends
    change_list = dict()  # Of list() of dict()

    # Last client attribute pointer calls per attrib index
    last_vap_calls = dict()  # of dict()

    # Max client attrib size
    max_client_attrib_size = 0
    client_attrib_size_change = dict()

    # Decompress trace compressed binary for the analysis
    gzdata = decompress_trace_binary(trace_dir, is_verbose)

    for trace_file_num, trace_file in enumerate(trace_files):
        if '.cpp' not in trace_file and '.h' not in trace_file:
            continue

        with open(trace_file, 'r', encoding='utf-8', errors='ignore') as f:
            filedata = f.readlines()
        change_list[trace_file_num] = list()  # Of dict()
        ucap_group = []
        trace_file_basename = os.path.basename(trace_file)

        for line_num, line in enumerate(filedata):
            # Do not print anything if the string is longer than the terminal column size to avoid spamming
            if is_verbose:
                progress_log = 'Processing file {} ({}/{}) | Line {}/{}'.format(
                    trace_file_basename, trace_file_num + 1, len(trace_files), line_num + 1,
                    len(filedata))
                if len(progress_log) < shutil.get_terminal_size().columns:
                    print(progress_log.ljust(shutil.get_terminal_size().columns), end='\r')

            if 'InitializeReplay' in line:
                client_attrib_size_change = {
                    'file_num': trace_file_num,
                    'line_num': line_num,
                    'new_line': line
                }  # Line will be updated later

            if 'UpdateClientArrayPointer' in line:
                # 'UpdateClientArrayPointerWithOffset' is not expected in the input trace.
                assert not 'UpdateClientArrayPointerWithOffset' in line, 'This type of trace cannot be analyzed.'
                ucap_group.append((line_num, line))
                output_stats['TotalUCAPCalls'] += 1

            if 'gClientArrays' in line:  # Expected in vertex attribute pointer calls or GLES1 equivalents
                client_array_index, client_array_offset = get_client_array_index_and_offset(line)
                last_vap_calls[client_array_index] = {
                    'file_num': trace_file_num,
                    'line_num': line_num,
                    'line': line,
                    'offset': client_array_offset
                }
                if client_array_offset != 0:
                    output_stats['ExistingNonZeroOffsetForClientArray'] += 1

            if 'glDraw' in line:
                if len(ucap_group) == 0:
                    # There is nothing to look at.
                    continue
                # We used ordered dict for this, since the attribute indices are sorted in a set of UCAP calls, and we want to check from lowest to highest index.
                ucap_info = OrderedDict()
                for ucap_line_num, ucap in ucap_group:
                    # Use extract_ucap_call_args() to acquire the parameters, and compare the memory spaces.
                    attr_index, start_offset, size = extract_ucap_call_args(ucap)
                    ucap_info[attr_index] = {
                        'start_offset': start_offset,
                        'size': size,
                        'line_num': ucap_line_num,
                        'line': ucap
                    }

                merged_idx = dict()
                merged_offsets = dict()
                merged_lists = dict(
                )  # Per merge group, shows the set of attributes merged together.
                merged_idx, merged_offsets, merged_lists = get_merged_attribute_data(
                    gzdata, ucap_info)

                for attr_index, attr_data in ucap_info.items():
                    # Change the line about UCAP
                    new_line = attr_data['line'].replace(
                        'UpdateClientArrayPointer({}'.format(attr_index),
                        'UpdateClientArrayPointerWithOffset({}'.format(
                            merged_idx[attr_index])).replace(
                                ');', ', {});'.format(merged_offsets[attr_index]))
                    change_list[trace_file_num].append({
                        'file_num': trace_file_num,
                        'line_num': attr_data['line_num'],
                        'new_line': new_line
                    })

                    # Determine the maximum client attrib size
                    max_client_attrib_size = max(max_client_attrib_size,
                                                 size + merged_offsets[attr_index])

                    # Change the line about the corresponding VAP call. Then remove the last VAP call from the dict.
                    if attr_index in last_vap_calls:
                        new_line = last_vap_calls[attr_index]['line'].replace(
                            'gClientArrays[{}]'.format(attr_index), 'gClientArrays[{}]{}'.format(
                                merged_idx[attr_index], ' + {}'.format(merged_offsets[attr_index])
                                if merged_offsets[attr_index] != 0 else ''))
                        change_list[trace_file_num].append({
                            'file_num': last_vap_calls[attr_index]['file_num'],
                            'line_num': last_vap_calls[attr_index]['line_num'],
                            'new_line': new_line
                        })
                        del last_vap_calls[attr_index]

                # Collect and return stats regarding count, merging/not merging, single cases (where we only have one UCAP, so there is no merge possible), etc.
                output_stats['TotalGroupCount'] += 1
                if len(merged_lists) == 1 and len(ucap_info) > 1:
                    output_stats['FullyMergedGroupCount'] += 1
                if len(merged_lists) > 1 and len(merged_lists) < len(ucap_info) and len(
                        ucap_info) > 1:
                    output_stats['PartiallyMergedGroupCount'] += 1
                if len(merged_lists) == 1 and len(ucap_info) == 1:
                    output_stats['OneMemberGroupCount'] += 1
                if len(merged_lists) > 1 and len(merged_lists) == len(ucap_info):
                    output_stats['UnmergedGroupCount'] += 1

                # End of processing the UCAP calls for the draw call. Clean up ucap_group to continue.
                ucap_group = []

    # Compressed data is no longer needed
    del gzdata

    # Finalize the change related to the max client attrib size
    client_attrib_size_change = get_updated_max_client_attrib_size_change(
        client_attrib_size_change, max_client_attrib_size)
    change_list[client_attrib_size_change['file_num']].append(client_attrib_size_change)
    output_stats['MaxClientArraySize'] = max_client_attrib_size

    # Apply changes if needed
    if apply_changes:
        apply_change_list_to_trace_files(trace_dir, change_list, is_verbose)
        if is_verbose:
            print('Changes applied')

    if is_verbose:
        print('Update complete')

    return output_stats, change_list


def main():
    """
  This script intends to take a list of trace names and analyze
  how interleaved its client array data is (if any).
  """
    parser = argparse.ArgumentParser()
    parser.add_argument('--trace', help='Trace name to look into for attribute merge', default='')
    parser.add_argument(
        '--tracelist',
        help='List of trace names (json file) to look into for attribute merge',
        default='')
    parser.add_argument(
        '--apply-changes',
        '-a',
        help='Apply changes to the code to merge interleaved client attributes',
        action='store_true')
    parser.add_argument(
        '--output-dir',
        '-o',
        help='Parent directory of `merged_traces/` for adding the updated traces',
        default='')
    parser.add_argument('--verbose', '-v', help='Indicates verbose output', action='store_true')
    args = parser.parse_args()

    if not args.trace and not args.tracelist:
        print(
            'ERROR: No trace given for processing. Please use --trace for a single trace or --tracelist for a JSON file containing a list of traces.'
        )
        return
    if args.trace and args.tracelist:
        print('ERROR: Cannot use --trace and --tracelist together.')
        return
    if args.output_dir and not args.apply_changes:
        print('ERROR: Output directory not used without applied changes')
        return

    should_apply_changes = args.apply_changes
    output_dir = os.path.join(args.output_dir, 'merged_traces')

    trace_name_list = list()

    if args.trace:
        trace_name_list.append(args.trace)

    if args.tracelist:
        with open(args.tracelist, 'r') as json_trace_list:
            tracelist = json.loads(json_trace_list.read()
                                  )  # Expected JSON format is similar to restricted_traces.json
        json_trace_names = [elem.split()[0] for elem in tracelist['traces']]
        trace_name_list.extend(json_trace_names)

    for traceid, trace_name in enumerate(trace_name_list):
        if args.verbose:
            print('Processing trace `{}` ({}/{})'.format(trace_name, traceid + 1,
                                                         len(trace_name_list)))

        trace_dir = os.path.join(SCRIPT_DIR, trace_name)
        if not os.path.exists(trace_dir):
            if args.verbose:
                print('Trace `{}` does not exist'.format(trace_name))
            continue

        # If no changes are applied, there is no need for a new directory
        if should_apply_changes:
            if not os.path.exists(output_dir):
                os.makedirs(output_dir)
            new_trace_dir = os.path.join(output_dir, trace_name)

            if os.path.exists(new_trace_dir):
                shutil.rmtree(new_trace_dir)
            shutil.copytree(trace_dir, new_trace_dir)
            trace_dir = new_trace_dir

            for file in os.listdir(new_trace_dir):
                os.chmod(os.path.join(new_trace_dir, file), stat.S_IREAD | stat.S_IWRITE)

        # Update the code to merge the interleaved attributes
        output_stats, _ = analyze_trace_for_interleaved_attributes(trace_dir, should_apply_changes,
                                                                   args.verbose)
        if args.verbose:
            print('Output for attribute memory comparison for trace `{}`: {}\n'.format(
                trace_name, output_stats))


if __name__ == '__main__':
    sys.exit(main())

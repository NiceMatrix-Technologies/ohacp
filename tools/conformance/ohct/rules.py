# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Rules checked on everything the device sends, during every case. The id starts with the spec section."""

RULES = {
    "1.4-format": "Messages have valid lengths, assigned values and reserved bits of 0",
    "2.4-size": "Link packets fit the ATT MTU and carry data",
    "2.4-lseq": "LSEQ counts every link packet",
    "2.4-fragments": "Fragments of a message are contiguous and complete",
    "2.4-length": "Messages are not longer than dev_tx_max",
    "2.5-channel": "The reserved channel 3 is not used",
    "2.5-order": "SEGMENT_STARTED comes before the audio of the segment",
    "3.1-response": "Responses belong to a request and carry assigned status codes",
    "3.1-event": "Events have assigned codes; call and recording states go to all sessions",
    "4.3-lc3": "The reserved codec LC3 is not used",
    "4.4-segment": "Segment numbers and ranges go up, a segment keeps its description",
    "4.4-track": "Track descriptions match the codec",
    "4.5-first-seq": "A segment continues the frame numbers of the previous one",
    "4.5-media-time": "The number of frames follows the time that passed",
    "4.5-position": "POSITION comes before the audio of a segment and after large jumps",
    "4.7-continuity": "LIVE: every frame is sent or reported as a gap",
    "4.7-gap": "Gap reasons fit the channel",
    "4.8-anchor": "Time anchors agree with the frame count",
    "5.6-message": "Catch-up messages belong to a fetch and stay inside a segment",
    "5.10-buffer-rate": "BUFFER_STATE at most once per second",
    "6.6-encrypted": "Every audio track is encrypted",
    "6.6-frames": "Decrypted frames are valid frames of the codec",
    "6.6-same-frame": "A frame is the same in live audio and catch-up",
}
# Checked with every packet, message or audio message rather than counted one by one.
PACKETS = ("1.4-format", "2.4-size", "2.4-lseq", "2.4-fragments", "2.4-length", "2.5-channel")
AUDIO = ("2.5-order", "4.3-lc3")

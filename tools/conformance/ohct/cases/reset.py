# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""Factory reset (spec 6.3, 6.9). Erases the earphone: only with --allow-reset or a simulated device."""
from .. import messages
from ..registry import FEAT, ST
from ..suite import case
from .store import listed, recorded


def one_more(t, app):
    """The identifier of a recording that is started and stopped at once."""
    recording = t.start(app)[0]
    t.stop(app, recording)
    return recording


@case("6.9-2", "A factory reset removes every binding and recording", "6.3, 6.9, 5.1", stage="reset")
def factory_reset(t):
    if not (t.simulated or t.options.allow_reset):
        t.skip("erases the earphone; allow it with --allow-reset")
    app = t.app
    kept = recorded(t, app) if t.has(FEAT.SPOOL) else None
    t.call(False)
    used, identity = one_more(t, app), messages.info(t.phone.transport.info()).device_id
    old = app.binding
    if not t.simulated:
        t.phone.disconnect()
    t.op.do("reset")
    if not t.simulated:
        t.op.ask({"en": "Press Enter when the earphone is on again. ", "zh": "耳机重新开机后按回车。 "}[t.op.lang])
        t.hello = None
        t.phone.connect()
    t.phone.run(500)
    for bound, _ in list(t.bound):
        t.forget(bound)
    app = t.new_app("after the reset")
    app.binding = old
    t.status(app.authenticate(wrong=True), ST.AUTH_FAILED)
    app.binding = None
    if kept is not None:
        t.equal([i for i in listed(t, t.app)[1] if i.recording == kept], [], "recordings after the reset")
    if messages.info(t.phone.transport.info()).device_id == identity:
        t.check(one_more(t, t.app) != used, "recording_id used again after the reset, with the same device_id")

# SPDX-FileCopyrightText: 2026 NiceMatrix Technologies Inc. and the OHACP contributors
# SPDX-License-Identifier: Apache-2.0
"""What a person does during a test: the wearer's button, the phone call. With a simulated device the
console commands do it; with a real earphone the person at the desk is asked."""
from .registry import CALL, EV, ROUTE

# action: (console commands, English, Chinese)
ACTIONS = {
    "confirm": (["accept"], "Confirm the binding on the earphone (its button or the charging case).",
                "请在耳机上确认绑定（按键或充电盒按键）。"),
    "reject": (["reject"], "Refuse the binding on the earphone. If it has no way to refuse, do nothing for 30 s.",
               "请在耳机上拒绝绑定；耳机没有拒绝操作时，30 秒内什么都不要按。"),
    "call": (["call in", "answer"], "Start a phone call with the audio on the earphone, and keep it running.",
             "请打一通电话，声音走耳机，先不要挂断。"),
    "call_number": (["call in +1 (780) 555-0123", "answer"],
                    "Call the phone from another phone that shows its number, answer, with the audio on the earphone.",
                    "请用另一部显示号码的手机打进来并接听，声音走耳机。"),
    "hangup": (["hangup"], "End the phone call.", "请挂断电话。"),
    "away": (["route phone"], "Move the call audio from the earphone to the phone (in the call screen).",
             "请在通话界面把声音从耳机切到手机。"),
    "back": (["route ear"], "Move the call audio back to the earphone.", "请把通话声音切回耳机。"),
    "listen": (["anc on"], "Change the listening mode on the earphone (ANC, transparency or off).",
               "请在耳机上切换一次听音模式（降噪、通透或关闭）。"),
    "switch": (["switch"], "Make the other earbud the primary one (for example put the primary into the case).",
               "请让另一只耳机成为主耳（例如把主耳放进充电盒）。"),
    "setting": (["latency on"], "Change a setting on the earphone itself (for example low latency with its button).",
                "请直接在耳机上改一项设置（例如用按键打开低延迟）。"),
    "wear": (["wear l on"], "Put the left earbud on (or change what the earphone reports in another way).",
             "请戴上左耳（或用别的方式改变耳机上报的状态）。"),
    "take off": (["wear l off"], "Take the earbud off again.", "请把耳机摘下来。"),
    "reset": (["reset"], "Reset the earphone to factory settings.", "请把耳机恢复出厂设置。"),
}
WAITING = {"en": "waiting ...", "zh": "等待中……"}
PRESS_ENTER = {"en": "Press Enter when done.", "zh": "完成后按回车。"}


class Operator:
    def __init__(self, phone, lang="en", say=print, ask=input):
        self.phone, self.lang, self.say, self.ask = phone, lang, say, ask
        self.simulated = phone.transport.simulated
        self.in_call = False

    def do(self, action):
        commands, en, zh = ACTIONS[action]
        if self.simulated:
            for c in commands:
                self.phone.transport.console(c)
        else:
            self.say(f"\n>>> {zh if self.lang == 'zh' else en}")

    def _until(self, action, reached, seconds=180):
        """Does action and waits until reached() is true; a disconnected phone cannot see it and asks."""
        self.do(action)
        if not self.phone.connected:
            if not self.simulated:
                self.ask(PRESS_ENTER[self.lang] + " ")
            return True
        return bool(self.phone.wait(reached, 1000 if self.simulated else seconds * 1000))

    def _call_event(self, action, state, route):
        since = len(self.phone.events)
        return self._until(action, lambda: self.phone.event(
            EV.CALL_STATE, since, lambda v: v.state == state and (route is None or v.route == route)))

    def call(self, action="call"):
        ok = self._call_event(action, CALL.ACTIVE, ROUTE.DEVICE)
        self.in_call = True
        return ok

    def hangup(self):
        ok = self._call_event("hangup", CALL.IDLE, None)
        self.in_call = False
        return ok

    def route(self, on_earphone):
        return self._call_event("back" if on_earphone else "away", CALL.ACTIVE, ROUTE.DEVICE if on_earphone else ROUTE.OTHER)

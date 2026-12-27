# SPDX-License-Identifier: GPL-3.0-only
"""A window over installer/dashboard.py: the same checks and steps, with buttons instead of a command line, and the
layout editor.

usage: pythonw installer/launcher.pyw
In a release package the built app is in the folder payload/ one level up; in the repository it is in build/.
"""
import contextlib
import os
import queue
import sys
import threading
import tkinter as tk
import traceback
import webbrowser
from pathlib import Path
from tkinter import filedialog, messagebox, scrolledtext, ttk

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.dont_write_bytecode = True
import dashboard as m
import layouts

PACKAGED = (layouts.ROOT / "payload").is_dir()
if PACKAGED:
    m.PAYLOAD_DIR = layouts.ROOT / "payload"
    m.SYMBOLS = m.PAYLOAD_DIR / "reader-symbols.txt"
    m.REFERENCE_LIBS = layouts.ROOT / "no-reference"
    m.BACKUPS = layouts.ROOT.parent / "backups"
    m.BUILD_COMMAND = "the download is incomplete: extract the whole zip again"

NEEDS = ("You need: an NBT head unit on which you ALREADY have root SSH access, REMOTE_HMI and TERMINAL_UI coded, "
         "an ENET cable and a battery charger on the car. This program does not root the head unit.")
RISK = ("Unofficial hobby project, tried on one car only (2014 F10 520d). Installing modifies the head unit and can "
        "leave it unusable.")


class Writer:
    """stdout of the installer, passed to the window through the queue"""

    def __init__(self, events):
        self.events = events

    def write(self, text):
        self.events.put(("text", text))
        return len(text)

    def flush(self):
        pass


class Window:
    def __init__(self, root):
        self.root = root
        self.events = queue.Queue()
        self.busy = False
        root.title("F10 iDrive Dashboard - installer")
        root.minsize(720, 560)
        frame = ttk.Frame(root, padding=12)
        frame.pack(fill="both", expand=True)

        for text in (NEEDS, RISK):
            label = ttk.Label(frame, text=text, wraplength=690, justify="left")
            label.pack(anchor="w", fill="x", pady=(0, 6))
            label.bind("<Configure>", lambda e: e.widget.configure(wraplength=e.width - 4))

        fields = ttk.Frame(frame)
        fields.pack(anchor="w", pady=4)
        self.ip = tk.StringVar(value="169.254.199.99")
        self.password = tk.StringVar()
        ttk.Label(fields, text="Head unit address").grid(row=0, column=0, sticky="w", padx=(0, 8))
        ttk.Entry(fields, textvariable=self.ip, width=24).grid(row=0, column=1, sticky="w", pady=2)
        ttk.Label(fields, text="Root password").grid(row=1, column=0, sticky="w", padx=(0, 8))
        ttk.Entry(fields, textvariable=self.password, width=24, show="*").grid(row=1, column=1, sticky="w", pady=2)
        ttk.Label(fields, text="(not saved)").grid(row=1, column=2, sticky="w", padx=8)

        self.accepted = tk.BooleanVar(value=False)
        ttk.Checkbutton(frame, text="I have read the above and install at my own risk",
                        variable=self.accepted, command=self.refresh).pack(anchor="w", pady=4)

        row = ttk.Frame(frame)
        row.pack(anchor="w", pady=4)
        self.buttons = {}
        for action, title in (("check", "1. Check the car"), ("install", "2. Install"),
                              ("status", "3. Status and logs"), ("uninstall", "Uninstall"),
                              ("restart", "Restart iDrive")):
            button = ttk.Button(row, text=title, command=lambda a=action: self.start(a))
            button.pack(side="left", padx=(0, 8))
            self.buttons[action] = button

        row = ttk.Frame(frame)
        row.pack(anchor="w", pady=4)
        ttk.Label(row, text="Layout (optional)").pack(side="left", padx=(0, 8))
        tools = [("editor", "Open the editor", self.editor), ("layout", "Use a saved layout...", self.choose_layout)]
        if layouts.ORIGINAL.is_file():
            tools.append(("original", "Original layout", lambda: self.use_layout(layouts.ORIGINAL)))
        for name, title, command in tools:
            button = ttk.Button(row, text=title, command=command)
            button.pack(side="left", padx=(0, 8))
            self.buttons[name] = button

        self.log = scrolledtext.ScrolledText(frame, height=18, wrap="word", font=("Consolas", 10), state="disabled")
        self.log.pack(fill="both", expand=True, pady=(8, 0))
        self.write("Plug in the ENET cable, switch the ignition on, then press '1. Check the car' (it only reads).\n")
        root.protocol("WM_DELETE_WINDOW", self.close)
        self.refresh()
        self.poll()

    def refresh(self):
        for action, button in self.buttons.items():
            allowed = not self.busy and (action != "install" or self.accepted.get())
            button.state(["!disabled"] if allowed else ["disabled"])

    def write(self, text):
        self.log.configure(state="normal")
        self.log.insert("end", text)
        self.log.see("end")
        self.log.configure(state="disabled")

    def start(self, action):
        if self.busy:
            return
        password, ip = self.password.get(), self.ip.get().strip()
        if not password or not ip:
            messagebox.showinfo("F10 Dashboard", "Type the head unit's address and root password first.")
            return
        self.background(action, self.work, action, ip, password)

    def background(self, title, target, *arguments):
        self.busy = True
        self.refresh()
        self.write(f"\n=== {title} ===\n")
        threading.Thread(target=target, args=arguments, daemon=True).start()

    def editor(self):
        if not self.busy:
            self.background("editor", self.edit)

    def choose_layout(self):
        if self.busy:
            return
        downloads = Path.home() / "Downloads"
        chosen = filedialog.askopenfilename(
            title="The layout.json saved by the editor", filetypes=[("Layout", "*.json"), ("All files", "*.*")],
            initialdir=str(downloads if downloads.is_dir() else Path.home()))
        if chosen:
            self.use_layout(Path(chosen))

    def use_layout(self, source):
        if not self.busy:
            self.background("layout", self.layout, source)

    def edit(self):
        """in its own thread"""
        try:
            self.events.put(("text", "Making the editor, a few seconds...\n"))
            page = layouts.open_editor()
            self.events.put(("open", page))
            self.events.put(("text", "It opens in your browser. Arrange the page, press 'Save layout.json' there, then "
                                     "press 'Use a saved layout...' here.\n"))
        except (layouts.LayoutError, OSError) as e:
            self.events.put(("text", f"{e}\n"))
        finally:
            self.events.put(("end",))

    def layout(self, source):
        """in its own thread"""
        try:
            self.events.put(("text", f"Drawing the page from {source.name}, up to a minute...\n"))
            report = layouts.apply(source, m.PAYLOAD_DIR)
            self.events.put(("text", report + "\nThe layout is ready. Press '2. Install' to put it on the car.\n"))
        except (layouts.LayoutError, OSError) as e:
            self.events.put(("text", f"{e}\nThe previous layout is kept.\n"))
        finally:
            self.events.put(("end",))

    def work(self, action, ip, password):
        """runs in its own thread; talks to the window only through the queue"""
        out = Writer(self.events)
        m.root_password = lambda: password
        m.confirm = self.ask
        try:
            with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
                code = m.main([action, f"--ip={ip}"])
            out.write("\nDone.\n" if code == 0 else "\nStopped, see the message above.\n")
        except BaseException:
            out.write("\nUnexpected error:\n" + traceback.format_exc())
        finally:
            self.events.put(("end",))

    def ask(self, question, assume):
        """dashboard.confirm, as a Yes / No box shown by the window's thread"""
        answer, done = [False], threading.Event()
        self.events.put(("ask", question, answer, done))
        done.wait()
        return answer[0]

    def poll(self):
        try:
            while True:
                event = self.events.get_nowait()
                if event[0] == "text":
                    self.write(event[1])
                elif event[0] == "open":
                    open_page(event[1])
                elif event[0] == "ask":
                    _, question, answer, done = event
                    answer[0] = messagebox.askyesno("Please confirm", question, default="no", icon="warning")
                    done.set()
                else:
                    self.busy = False
                    self.refresh()
        except queue.Empty:
            pass
        self.root.after(80, self.poll)

    def close(self):
        if self.busy and not messagebox.askyesno(
                "Still working", "An operation is running. Closing now leaves it unfinished. Close anyway?",
                default="no", icon="warning"):
            return
        self.root.destroy()


def open_page(path):
    if hasattr(os, "startfile"):
        os.startfile(path)
    else:
        webbrowser.open(Path(path).as_uri())


def main():
    root = tk.Tk()
    Window(root)
    root.mainloop()


if __name__ == "__main__":
    main()

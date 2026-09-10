import threading
import wx
import serial
import serial.tools.list_ports

class PedalConfigApp(wx.Frame):
    def __init__(self):
        super().__init__(None, title="XIAO Foot Pedal USB Configurator", size=(500, 520))
        
        self.serial_conn = None
        self.selected_key = 'm'
        
        panel = wx.Panel(self)
        vbox = wx.BoxSizer(wx.VERTICAL)
        
        # Port Selection & Connection Header
        conn_box = wx.BoxSizer(wx.HORIZONTAL)
        conn_box.Add(wx.StaticText(panel, label="COM Port:"), 0, wx.ALIGN_CENTER_VERTICAL | wx.ALL, 5)
        
        self.port_choice = wx.Choice(panel, choices=self.get_serial_ports())
        conn_box.Add(self.port_choice, 1, wx.ALIGN_CENTER_VERTICAL | wx.ALL, 5)
        
        self.refresh_btn = wx.Button(panel, label="Refresh", size=(70, -1))
        self.refresh_btn.Bind(wx.EVT_BUTTON, self.on_refresh_ports)
        conn_box.Add(self.refresh_btn, 0, wx.ALL, 5)
        
        self.connect_btn = wx.Button(panel, label="Connect")
        self.connect_btn.Bind(wx.EVT_BUTTON, self.on_connect_click)
        conn_box.Add(self.connect_btn, 0, wx.ALL, 5)
        
        vbox.Add(conn_box, 0, wx.EXPAND | wx.ALL, 10)
        
        self.status_label = wx.StaticText(panel, label="Status: Disconnected")
        vbox.Add(self.status_label, 0, wx.LEFT | wx.BOTTOM, 10)  # Fixed typo from 0. to 0
        
        vbox.Add(wx.StaticLine(panel), 0, wx.EXPAND | wx.ALL, 5)
        
        # Config Area Container (Disabled by default)
        self.config_panel = wx.Panel(panel)
        config_vbox = wx.BoxSizer(wx.VERTICAL)
        
        # Modifiers Selection
        config_vbox.Add(wx.StaticText(self.config_panel, label="1. Select Modifier Keys:"), 0, wx.ALL, 5)
        mod_box = wx.BoxSizer(wx.HORIZONTAL)
        self.chk_ctrl = wx.CheckBox(self.config_panel, label="Ctrl")
        self.chk_ctrl.SetValue(True)
        self.chk_shift = wx.CheckBox(self.config_panel, label="Shift")
        self.chk_shift.SetValue(True)
        self.chk_alt = wx.CheckBox(self.config_panel, label="Alt")
        
        mod_box.Add(self.chk_ctrl, 0, wx.ALL, 5)
        mod_box.Add(self.chk_shift, 0, wx.ALL, 5)
        mod_box.Add(self.chk_alt, 0, wx.ALL, 5)
        config_vbox.Add(mod_box, 0, wx.ALL, 5)
        
        # Virtual Keyboard Section
        config_vbox.Add(wx.StaticText(self.config_panel, label="2. Select Target Key:"), 0, wx.TOP | wx.LEFT, 10)
        
        self.key_display = wx.StaticText(self.config_panel, label="Current Target Key: 'M'")
        font = self.key_display.GetFont()
        font.SetPointSize(12)
        font.SetWeight(wx.FONTWEIGHT_BOLD)
        self.key_display.SetFont(font)
        config_vbox.Add(self.key_display, 0, wx.ALL, 10)
        
        # Virtual Keyboard Grid
        grid_sizer = wx.GridSizer(rows=4, cols=10, hgap=4, vgap=4)
        keys = list("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")
        self.key_buttons = {}
        
        for k in keys:
            btn = wx.Button(self.config_panel, label=k, size=(35, 35))
            btn.Bind(wx.EVT_BUTTON, lambda evt, key=k.lower(): self.on_key_select(key))
            grid_sizer.Add(btn, 0, wx.ALL, 1)
            self.key_buttons[k.lower()] = btn
            
        config_vbox.Add(grid_sizer, 0, wx.ALIGN_CENTER | wx.ALL, 10)
        
        # Send Button
        self.send_btn = wx.Button(self.config_panel, label="Apply & Save Configuration to Pedal", size=(-1, 40))
        self.send_btn.Bind(wx.EVT_BUTTON, self.on_send_click)
        config_vbox.Add(self.send_btn, 0, wx.EXPAND | wx.ALL, 15)
        
        # Log Output Box
        config_vbox.Add(wx.StaticText(self.config_panel, label="Activity Log:"), 0, wx.LEFT, 5)
        self.log_ctrl = wx.TextCtrl(self.config_panel, style=wx.TE_MULTILINE | wx.TE_READONLY, size=(-1, 70))
        config_vbox.Add(self.log_ctrl, 1, wx.EXPAND | wx.ALL, 5)
        
        self.config_panel.SetSizer(config_vbox)
        vbox.Add(self.config_panel, 1, wx.EXPAND | wx.ALL, 5)
        
        panel.SetSizer(vbox)
        
        self.set_config_enabled(False)
        self.Centre()
        self.Show()

    def get_serial_ports(self):
        ports = serial.tools.list_ports.comports()
        return [port.device for port in ports]

    def on_refresh_ports(self, event):
        self.port_choice.Set(self.get_serial_ports())

    def set_config_enabled(self, enable):
        self.config_panel.Enable(enable)

    def on_connect_click(self, event):
        selected_port = self.port_choice.GetStringSelection()
        if not selected_port:
            wx.MessageBox("Please select a COM port first.", "Error", wx.OK | wx.ICON_ERROR)
            return
            
        try:
            self.serial_conn = serial.Serial(selected_port, 115200, timeout=1)
            self.status_label.SetLabel(f"Status: Connected to {selected_port}")
            self.connect_btn.Disable()
            self.port_choice.Disable()
            self.set_config_enabled(True)
            
            # Start background thread to listen for serial responses
            threading.Thread(target=self.read_serial_loop, daemon=True).start()
            self.log_message(f"Successfully opened {selected_port}")
        except Exception as e:
            wx.MessageBox(f"Failed to connect: {e}", "Error", wx.OK | wx.ICON_ERROR)

    def read_serial_loop(self):
        while self.serial_conn and self.serial_conn.is_open:
            try:
                line = self.serial_conn.readline().decode('utf-8').strip()
                if line:
                    wx.CallAfter(self.log_message, f"Pedal: {line}")
            except:
                break

    def log_message(self, text):
        self.log_ctrl.AppendText(text + "\n")

    def on_key_select(self, key):
        self.selected_key = key
        self.key_display.SetLabel(f"Current Target Key: '{key.upper()}'")

    def on_send_click(self, event):
        if not self.serial_conn or not self.serial_conn.is_open:
            return
            
        mods = []
        if self.chk_ctrl.GetValue(): mods.append("CTRL")
        if self.chk_shift.GetValue(): mods.append("SHIFT")
        if self.chk_alt.GetValue(): mods.append("ALT")
        
        mod_str = "+".join(mods) if mods else "NONE"
        command = f"SET:{mod_str},{self.selected_key}\n"
        
        try:
            self.serial_conn.write(command.encode('utf-8'))
            self.log_message(f"Sent: {command.strip()}")
        except Exception as e:
            self.log_message(f"Send failed: {e}")

if __name__ == "__main__":
    app = wx.App(False)
    frame = PedalConfigApp()
    app.MainLoop()
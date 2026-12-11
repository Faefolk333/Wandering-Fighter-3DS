"""One original EXE, one build button. All feedback stays inside the window."""
import os,queue,runpy,sys,threading,time,traceback
from pathlib import Path

def worker():
    path=Path(sys.argv[2]).resolve()
    if path.suffix!='.py' or not path.is_file():raise ValueError('Invalid internal recipe')
    sys.argv=sys.argv[2:];sys.path.insert(0,str(path.parent));runpy.run_path(str(path),run_name='__main__')

def main(smoke=False):
    import tkinter as tk
    from tkinter import ttk,filedialog
    try:from .pipeline import Builder,discover,project_root
    except ImportError:from pipeline import Builder,discover,project_root
    root=tk.Tk();root.title('Wandering Fighter Converter');root.geometry('740x650');root.minsize(650,620);root.configure(bg='#002800')
    if smoke:root.withdraw()
    style=ttk.Style(root);style.theme_use('clam')
    style.configure('TFrame',background='#002800');style.configure('TLabel',background='#002800',foreground='#ffcb2c',font=('Segoe UI',11))
    style.configure('TButton',font=('Segoe UI',11),padding=10);style.configure('TEntry',font=('Segoe UI',11))
    style.configure('Horizontal.TProgressbar',background='#ffcb2c',troughcolor='#001600')
    frame=ttk.Frame(root,padding=30);frame.pack(fill='both',expand=True)
    ttk.Label(frame,text='WANDERING FIGHTER',font=('Georgia',25,'bold')).pack(pady=(8,5))
    ttk.Label(frame,text='Your PC game. Ready for Nintendo 3DS.',anchor='center').pack(pady=(0,30))
    game=tk.StringVar();status=tk.StringVar(value='Choose your original English PC game to begin.');destination=tk.StringVar();clock=tk.StringVar();messages=queue.Queue()
    running=False;started=0;output=None
    ttk.Label(frame,text='Original Wandering fighter.exe').pack(anchor='w',pady=(0,6))
    line=ttk.Frame(frame);line.pack(fill='x')
    entry=ttk.Entry(line,textvariable=game);entry.pack(side='left',fill='x',expand=True)
    def choose_game():
        path=filedialog.askopenfilename(title='Choose your original Wandering fighter.exe',filetypes=[('Original PC game','*.exe')])
        if path:game.set(path)
    browse=ttk.Button(line,text='Choose EXE',command=choose_game);browse.pack(side='left',padx=(8,0))
    ttk.Label(frame,text='Everything stays on this PC. Your game is never run or uploaded.',font=('Segoe UI',9),wraplength=560).pack(anchor='w',pady=(9,20))
    progress=ttk.Progressbar(frame,maximum=100);progress.pack(fill='x')
    ttk.Label(frame,textvariable=status,wraplength=560).pack(anchor='w',pady=(10,4))
    ttk.Label(frame,textvariable=clock,font=('Segoe UI',9)).pack(anchor='w')
    ttk.Label(frame,textvariable=destination,wraplength=560,font=('Segoe UI',9)).pack(anchor='w',pady=(4,8))
    buttons=ttk.Frame(frame);buttons.pack(fill='x',pady=(8,10))
    logs=tk.Text(frame,height=9,bg='#001600',fg='#ffcb2c',font=('Consolas',9),wrap='word',state='disabled')
    def toggle_log():
        if logs.winfo_manager():logs.pack_forget();details.configure(text='Show details')
        else:logs.pack(fill='both',expand=True,pady=(8,0));details.configure(text='Hide details')
    details=ttk.Button(buttons,text='Show details',command=toggle_log);details.pack(side='left')
    def open_output():
        if output and output.is_dir():os.startfile(output)
    opened=ttk.Button(buttons,text='Open folder',command=open_output,state='disabled');opened.pack(side='left',padx=8)
    def start():
        nonlocal running,started,output
        if running:return
        selected=game.get().strip().strip('"')
        if not selected:status.set('Choose your original game EXE first.');return
        running=True;started=time.monotonic();build.configure(state='disabled');browse.configure(state='disabled');entry.configure(state='disabled');opened.configure(state='disabled');progress['value']=0
        status.set('Checking your game…')
        desktop=Path.home()/'Desktop';base=desktop if desktop.is_dir() else Path.home()
        output=base/('Wandering-Fighter-'+time.strftime('%Y%m%d-%H%M%S'))
        while output.exists():output=base/(output.name+'-new')
        destination.set('Output: '+str(output))
        def task():
            try:
                result=Builder(project_root(),output,discover(),log=lambda m:messages.put(('log',m)),progress=lambda v,m:messages.put(('progress',v,m))).run(selected)
                messages.put(('done',str(result)))
            except Exception as error:
                messages.put(('log',traceback.format_exc()))
                messages.put(('error',str(error)))
        threading.Thread(target=task,daemon=True).start()
    build=ttk.Button(buttons,text='Build for 3DS',command=start);build.pack(side='right')
    ttk.Label(frame,text='First build: downloads tools automatically (internet required).\nNext builds reuse local tools and verified results. Personal CIA files stay private.',font=('Segoe UI',9),wraplength=560).pack(anchor='w',pady=(10,0))
    def drain():
        nonlocal running
        for _ in range(150):
            try:item=messages.get_nowait()
            except queue.Empty:break
            if item[0]=='log':
                logs.configure(state='normal');logs.insert('end',str(item[1])+'\n')
                if int(logs.index('end-1c').split('.')[0])>1500:logs.delete('1.0','400.0')
                logs.see('end');logs.configure(state='disabled')
            elif item[0]=='progress':progress['value']=item[1];status.set(item[2])
            else:
                running=False;build.configure(state='normal',text='Build again' if item[0]=='done' else 'Retry');browse.configure(state='normal');entry.configure(state='normal')
                opened.configure(state='normal' if output and output.is_dir() else 'disabled')
                if item[0]=='done':status.set('Finished — your CIA and 3DSX are ready.');progress['value']=100
                else:status.set('Could not finish: '+item[1]);messages.put(('log',item[1]))
        if running:clock.set('Elapsed: '+time.strftime('%M:%S',time.gmtime(time.monotonic()-started)))
        root.after(100,drain)
    def close():
        if running:status.set('Build is running. Please leave this window open until it finishes.');return
        root.destroy()
    root.protocol('WM_DELETE_WINDOW',close)
    if smoke:
        root.update_idletasks();start()
        assert status.get()=='Choose your original game EXE first.' and not running
        game.set(str(Path(__file__)));start()
        deadline=time.monotonic()+10
        while running and time.monotonic()<deadline:root.update();drain();time.sleep(.02)
        assert not running and status.get().startswith('Could not finish: Unsupported game.')
        assert output is not None and not output.exists()
        assert all(not isinstance(w,tk.Toplevel) for w in root.winfo_children())
        root.destroy();print('GUI_SMOKE_OK: empty input and invalid EXE handled inline, no result windows');return
    root.after(100,drain);root.mainloop()

if __name__=='__main__':
    if len(sys.argv)>2 and sys.argv[1]=='--worker':worker()
    elif len(sys.argv)==2 and sys.argv[1]=='--ui-smoke':main(smoke=True)
    elif len(sys.argv)>1:
        try:from .pipeline import main as cli
        except ImportError:from pipeline import main as cli
        cli()
    else:
        if getattr(sys,'frozen',False) and os.name=='nt':
            import ctypes
            owners=(ctypes.c_ulong*2)()
            if ctypes.windll.kernel32.GetConsoleProcessList(owners,2)==1:ctypes.windll.user32.ShowWindow(ctypes.windll.kernel32.GetConsoleWindow(),0)
        main()

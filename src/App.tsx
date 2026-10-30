import React, { useState, useEffect, useRef } from 'react';
import { 
  Shield, Wand2, Flame, Skull, Dog, Sparkles, Sliders, Play, Square, RefreshCw, 
  Settings2, Disc, Layers, Volume2, Cpu, Award, BookOpen, Radio, Zap
} from 'lucide-react';

interface PluginInfo {
  id: string;
  name: string;
  type: string;
  category: string;
  version: string;
  description: string;
  color: string;
  icon: React.ReactNode;
}

const PLUGINS: PluginInfo[] = [
  { id: 'forge', name: 'Forge', type: 'Industrial Transmuter', category: 'Batch II', version: '1.0.0', description: '3-Engine Industrial Transmuter (Ironclad, Mycelium, Crucible) with 5 gem knobs and tabbed pages.', color: 'from-amber-600 to-orange-700', icon: <Flame className="w-5 h-5" /> },
  { id: 'subburrow', name: 'Sub-Burrow', type: 'Sub-Frequency Excavator', category: 'Cantrips', version: '1.2.0', description: 'Teckel Excavator sub-frequency ground rumble generator with dynamic dirt kicking and barking resonator.', color: 'from-yellow-700 to-amber-900', icon: <Dog className="w-5 h-5" /> },
  { id: 'polymorph', name: 'Polymorph', type: 'Wild Morphic Glade', category: 'Cantrips', version: '1.2.0', description: '30-Animal Morphic engine with species-specific formants, grain stutters, and magical glade zap particles.', color: 'from-emerald-600 to-teal-800', icon: <Sparkles className="w-5 h-5" /> },
  { id: 'goblingate', name: 'Goblin Gate', type: 'Trench Delay Gate', category: 'Core Suite', version: '1.1.0', description: 'Trench delay gate with marching pixel goblins, rotating gear wheels, and explosive feedback.', color: 'from-lime-700 to-green-900', icon: <Shield className="w-5 h-5" /> },
  { id: 'gnomicide', name: 'Gnomicide', type: 'Mushroom Decay Saturation', category: 'Core Suite', version: '1.1.0', description: 'Mushroom patch saturation and spore distortion with gnomish garden sprites and toxic decay.', color: 'from-purple-700 to-fuchsia-900', icon: <Skull className="w-5 h-5" /> },
  { id: 'warband', name: 'Warband', type: 'Military Ensemble Bus', category: 'Core Suite', version: '2.0.0', description: 'War-table tactical bus processor with brass/percussion saturation and campaign spatial placement.', color: 'from-red-800 to-stone-900', icon: <Layers className="w-5 h-5" /> },
  { id: 'castbound', name: 'Castbound', type: 'Spellbinding Echo', category: 'Batch I', version: '1.0.0', description: 'Runed spatial echo and incantation reverb with glowing glyphs and arcane resonance.', color: 'from-blue-700 to-indigo-900', icon: <Wand2 className="w-5 h-5" /> },
  { id: 'lich', name: 'Lich', type: 'Phylactery Granular', category: 'Batch I', version: '1.0.0', description: 'Undead granular re-synthesizer with soul jar freezing and necrotic time-stretching.', color: 'from-cyan-700 to-slate-900', icon: <Disc className="w-5 h-5" /> },
];

export default function App() {
  const [selectedPlugin, setSelectedPlugin] = useState<string>('forge');
  const [activeCategory, setActiveCategory] = useState<string>('All');
  const [isPlaying, setIsPlaying] = useState<boolean>(false);
  const [preset, setPreset] = useState<string>('Default Factory');
  
  // Plugin Parameters state
  const [params, setParams] = useState<Record<string, number>>({
    drive: 50,
    frequency: 1000,
    resonance: 30,
    mix: 75,
    output: 0,
    // Forge specific
    engine: 0, // 0: Ironclad, 1: Mycelium, 2: Crucible
    flux: 45,
    crucibleHeat: 60,
    // Sub-Burrow specific
    subGain: 80,
    dirt: 40,
    barkSens: 50,
    // Polymorph specific
    species: 2, // 0: Frog, 1: Owl, 2: Badger, 3: Drake
    morphRate: 65,
    gladeSpace: 50,
  });

  const activePlugin = PLUGINS.find(p => p.id === selectedPlugin) || PLUGINS[0];

  const handleParamChange = (key: string, val: number) => {
    setParams(prev => ({ ...prev, [key]: val }));
  };

  // Web Audio simulation
  const audioCtxRef = useRef<AudioContext | null>(null);
  const oscRef = useRef<OscillatorNode | null>(null);

  const toggleAudio = () => {
    if (isPlaying) {
      if (oscRef.current) {
        oscRef.current.stop();
        oscRef.current.disconnect();
        oscRef.current = null;
      }
      setIsPlaying(false);
    } else {
      try {
        const ctx = new (window.AudioContext || (window as any).webkitAudioContext)();
        audioCtxRef.current = ctx;
        const osc = ctx.createOscillator();
        const gain = ctx.createGain();
        
        osc.type = selectedPlugin === 'subburrow' ? 'sawtooth' : 'sine';
        osc.frequency.setValueAtTime(selectedPlugin === 'subburrow' ? 55 : params.frequency, ctx.currentTime);
        
        gain.gain.setValueAtTime(0.15, ctx.currentTime);
        
        osc.connect(gain);
        gain.connect(ctx.destination);
        osc.start();
        oscRef.current = osc;
        setIsPlaying(true);
      } catch (e) {
        console.error('AudioContext error:', e);
        setIsPlaying(true);
      }
    }
  };

  useEffect(() => {
    return () => {
      if (oscRef.current) {
        try { oscRef.current.stop(); } catch(e){}
      }
    };
  }, []);

  const filteredPlugins = activeCategory === 'All' 
    ? PLUGINS 
    : PLUGINS.filter(p => p.category === activeCategory);

  return (
    <div className="min-h-screen bg-zinc-950 text-zinc-100 flex flex-col font-sans">
      {/* Top Navigation / Grimoire Header */}
      <header className="border-b border-zinc-800 bg-zinc-900/80 backdrop-blur px-6 py-4 flex items-center justify-between sticky top-0 z-50">
        <div className="flex items-center space-x-3">
          <div className="w-10 h-10 rounded-xl bg-gradient-to-br from-amber-600 to-orange-800 flex items-center justify-center shadow-lg shadow-amber-900/30">
            <BookOpen className="w-6 h-6 text-amber-100" />
          </div>
          <div>
            <h1 className="text-xl font-bold tracking-wide bg-gradient-to-r from-amber-200 via-orange-100 to-amber-400 bg-clip-text text-transparent">
              Audio Summoner Grimoire & Studio
            </h1>
            <p className="text-xs text-zinc-400">Summoner Kit VST3 Suite — Live Web Preview</p>
          </div>
        </div>

        {/* Global Controls */}
        <div className="flex items-center space-x-4">
          <button 
            onClick={toggleAudio}
            className={`px-4 py-2 rounded-lg font-medium text-sm flex items-center space-x-2 transition shadow-lg ${
              isPlaying 
                ? 'bg-rose-600 hover:bg-rose-500 text-white shadow-rose-900/30' 
                : 'bg-emerald-600 hover:bg-emerald-500 text-white shadow-emerald-900/30'
            }`}
          >
            {isPlaying ? <Square className="w-4 h-4 fill-current" /> : <Play className="w-4 h-4 fill-current" />}
            <span>{isPlaying ? 'Stop Audio Engine' : 'Test Audio Preview'}</span>
          </button>
        </div>
      </header>

      {/* Main Layout */}
      <div className="flex-1 flex flex-col md:flex-row overflow-hidden">
        {/* Sidebar Plugin List */}
        <aside className="w-full md:w-80 border-r border-zinc-800 bg-zinc-900/40 p-4 flex flex-col space-y-4 overflow-y-auto">
          <div className="flex space-x-1 bg-zinc-900 p-1 rounded-lg border border-zinc-800 text-xs">
            {['All', 'Cantrips', 'Batch I', 'Batch II', 'Core Suite'].map(cat => (
              <button
                key={cat}
                onClick={() => setActiveCategory(cat)}
                className={`flex-1 py-1.5 px-2 rounded-md font-medium transition ${
                  activeCategory === cat 
                    ? 'bg-amber-600/30 text-amber-300 border border-amber-600/50' 
                    : 'text-zinc-400 hover:text-zinc-200'
                }`}
              >
                {cat}
              </button>
            ))}
          </div>

          <div className="space-y-2">
            {filteredPlugins.map(p => (
              <button
                key={p.id}
                onClick={() => setSelectedPlugin(p.id)}
                className={`w-full text-left p-3 rounded-xl border transition flex items-start space-x-3 group ${
                  selectedPlugin === p.id 
                    ? 'bg-gradient-to-r from-amber-950/60 to-zinc-900 border-amber-500/50 shadow-md shadow-amber-950/40' 
                    : 'bg-zinc-900/60 border-zinc-800/80 hover:border-zinc-700 hover:bg-zinc-900'
                }`}
              >
                <div className={`w-10 h-10 rounded-lg bg-gradient-to-br ${p.color} flex items-center justify-center text-white shrink-0 shadow`}>
                  {p.icon}
                </div>
                <div className="flex-1 min-w-0">
                  <div className="flex items-center justify-between">
                    <h3 className="font-semibold text-zinc-100 truncate group-hover:text-amber-200">{p.name}</h3>
                    <span className="text-[10px] bg-zinc-800 text-zinc-400 px-1.5 py-0.5 rounded">{p.version}</span>
                  </div>
                  <p className="text-xs text-zinc-400 truncate">{p.type}</p>
                </div>
              </button>
            ))}
          </div>
        </aside>

        {/* Plugin UI Workspace / Preview */}
        <main className="flex-1 flex flex-col bg-zinc-950 p-6 overflow-y-auto">
          {/* Plugin Header Bar */}
          <div className="bg-zinc-900/90 border border-zinc-800 rounded-2xl p-6 mb-6 shadow-xl flex flex-col md:flex-row items-start md:items-center justify-between gap-4">
            <div className="flex items-center space-x-4">
              <div className={`w-16 h-16 rounded-2xl bg-gradient-to-br ${activePlugin.color} flex items-center justify-center text-white shadow-lg text-2xl`}>
                {activePlugin.icon}
              </div>
              <div>
                <div className="flex items-center space-x-2">
                  <h2 className="text-2xl font-bold text-zinc-100">{activePlugin.name}</h2>
                  <span className="text-xs bg-amber-500/20 text-amber-300 border border-amber-500/30 px-2 py-0.5 rounded-full font-medium">
                    {activePlugin.category}
                  </span>
                </div>
                <p className="text-sm text-zinc-400 mt-1">{activePlugin.description}</p>
              </div>
            </div>

            {/* Presets & Info */}
            <div className="flex items-center space-x-3 self-end md:self-auto">
              <div className="bg-zinc-950 border border-zinc-800 rounded-lg px-3 py-1.5 flex items-center space-x-2 text-xs">
                <span className="text-zinc-500">Preset:</span>
                <select 
                  value={preset} 
                  onChange={e => setPreset(e.target.value)}
                  className="bg-transparent text-zinc-200 focus:outline-none cursor-pointer"
                >
                  <option>Default Factory</option>
                  <option>Magical Crucible</option>
                  <option>Underground Tremor</option>
                  <option>Mushroom Spore Warp</option>
                </select>
              </div>
              <button 
                onClick={() => alert(`Rerolling randomness seed for ${activePlugin.name}`)}
                className="p-2 bg-zinc-800 hover:bg-zinc-700 text-zinc-300 rounded-lg transition"
                title="Reroll Seed"
              >
                <RefreshCw className="w-4 h-4" />
              </button>
            </div>
          </div>

          {/* Simulated Plugin Interface Canvas / UI */}
          <div className="flex-1 bg-gradient-to-b from-zinc-900/60 to-zinc-950 border border-zinc-800 rounded-2xl p-8 flex flex-col justify-between shadow-2xl relative overflow-hidden">
            {/* Background magical ambient glow */}
            <div className="absolute top-0 right-0 w-96 h-96 bg-amber-600/5 rounded-full blur-3xl pointer-events-none" />
            <div className="absolute bottom-0 left-0 w-96 h-96 bg-purple-600/5 rounded-full blur-3xl pointer-events-none" />

            {/* Dynamic Plugin Specific UI Panels */}
            <div className="relative z-10 grid grid-cols-1 lg:grid-cols-3 gap-8 items-center">
              
              {/* Left Column: Visual / Canvas Simulator */}
              <div className="bg-zinc-950/80 border border-zinc-800/80 rounded-xl p-6 flex flex-col items-center justify-center min-h-[260px] relative shadow-inner">
                <div className="absolute top-3 left-3 flex items-center space-x-2 text-xs text-zinc-400">
                  <Radio className="w-3.5 h-3.5 text-amber-500 animate-pulse" />
                  <span>Summoner Kit Codex Display</span>
                </div>

                {/* Plugin Specific Visualizer Animation */}
                {selectedPlugin === 'forge' && (
                  <div className="flex flex-col items-center space-y-3 py-6">
                    <div className="w-24 h-24 rounded-full bg-gradient-to-tr from-amber-700 via-orange-600 to-yellow-500 flex items-center justify-center shadow-xl shadow-orange-900/50 animate-pulse">
                      <Flame className="w-12 h-12 text-amber-100 animate-bounce" />
                    </div>
                    <span className="text-xs font-mono text-amber-400">ENGINE: {params.engine === 0 ? 'IRONCLAD' : params.engine === 1 ? 'MYCELIUM' : 'CRUCIBLE'}</span>
                    <span className="text-[10px] text-zinc-500">Crucible Heat: {params.crucibleHeat}°C</span>
                  </div>
                )}

                {selectedPlugin === 'subburrow' && (
                  <div className="flex flex-col items-center space-y-3 py-6">
                    <div className="w-32 h-20 rounded-xl bg-amber-900/40 border border-amber-700/50 flex flex-col items-center justify-center relative overflow-hidden">
                      <div className="absolute bottom-2 w-16 h-4 bg-amber-600 rounded-full animate-pulse" />
                      <Dog className="w-10 h-10 text-amber-200" />
                    </div>
                    <span className="text-xs font-mono text-amber-300">TECKEL EXCAVATOR ACTIVE</span>
                    <span className="text-[10px] text-zinc-500">Dirt Level: {params.dirt}% | Sub Gain: +{params.subGain}dB</span>
                  </div>
                )}

                {selectedPlugin === 'polymorph' && (
                  <div className="flex flex-col items-center space-y-3 py-6">
                    <div className="w-24 h-24 rounded-full bg-emerald-900/50 border border-emerald-600/50 flex items-center justify-center shadow-xl shadow-emerald-900/40">
                      <Sparkles className="w-10 h-10 text-emerald-300 animate-spin" />
                    </div>
                    <span className="text-xs font-mono text-emerald-300">30-ANIMAL MORPHIC GLADE</span>
                    <span className="text-[10px] text-zinc-500">Morph Rate: {params.morphRate}%</span>
                  </div>
                )}

                {selectedPlugin !== 'forge' && selectedPlugin !== 'subburrow' && selectedPlugin !== 'polymorph' && (
                  <div className="flex flex-col items-center space-y-3 py-6">
                    <div className="w-20 h-20 rounded-2xl bg-zinc-900 border border-zinc-700 flex items-center justify-center shadow-lg">
                      {activePlugin.icon}
                    </div>
                    <span className="text-xs font-mono text-zinc-300">{activePlugin.name} Engine Ready</span>
                    <span className="text-[10px] text-zinc-500">VST3 Processor & UI Synchronized</span>
                  </div>
                )}
              </div>

              {/* Right Columns: Knobs & Controls */}
              <div className="lg:col-span-2 grid grid-cols-1 sm:grid-cols-2 gap-6">
                
                {/* Control Card 1 */}
                <div className="bg-zinc-900/60 border border-zinc-800/80 rounded-xl p-5 flex flex-col space-y-4">
                  <div className="flex items-center justify-between">
                    <span className="text-sm font-medium text-zinc-200">Drive / Saturation</span>
                    <span className="text-xs font-mono text-amber-400">{params.drive}%</span>
                  </div>
                  <input 
                    type="range" 
                    min="0" 
                    max="100" 
                    value={params.drive} 
                    onChange={e => handleParamChange('drive', Number(e.target.value))}
                    className="w-full accent-amber-500 cursor-pointer"
                  />
                  <div className="flex justify-between text-[10px] text-zinc-500">
                    <span>Clean</span>
                    <span>Warm</span>
                    <span>Destroyed</span>
                  </div>
                </div>

                {/* Control Card 2 */}
                <div className="bg-zinc-900/60 border border-zinc-800/80 rounded-xl p-5 flex flex-col space-y-4">
                  <div className="flex items-center justify-between">
                    <span className="text-sm font-medium text-zinc-200">Cutoff Frequency</span>
                    <span className="text-xs font-mono text-amber-400">{params.frequency} Hz</span>
                  </div>
                  <input 
                    type="range" 
                    min="100" 
                    max="20000" 
                    step="100"
                    value={params.frequency} 
                    onChange={e => handleParamChange('frequency', Number(e.target.value))}
                    className="w-full accent-amber-500 cursor-pointer"
                  />
                  <div className="flex justify-between text-[10px] text-zinc-500">
                    <span>100Hz</span>
                    <span>10kHz</span>
                    <span>20kHz</span>
                  </div>
                </div>

                {/* Control Card 3 */}
                <div className="bg-zinc-900/60 border border-zinc-800/80 rounded-xl p-5 flex flex-col space-y-4">
                  <div className="flex items-center justify-between">
                    <span className="text-sm font-medium text-zinc-200">Resonance / Q</span>
                    <span className="text-xs font-mono text-amber-400">{params.resonance}%</span>
                  </div>
                  <input 
                    type="range" 
                    min="0" 
                    max="100" 
                    value={params.resonance} 
                    onChange={e => handleParamChange('resonance', Number(e.target.value))}
                    className="w-full accent-amber-500 cursor-pointer"
                  />
                  <div className="flex justify-between text-[10px] text-zinc-500">
                    <span>Flat</span>
                    <span>Sharp</span>
                    <span>Self-Osc</span>
                  </div>
                </div>

                {/* Control Card 4 */}
                <div className="bg-zinc-900/60 border border-zinc-800/80 rounded-xl p-5 flex flex-col space-y-4">
                  <div className="flex items-center justify-between">
                    <span className="text-sm font-medium text-zinc-200">Dry / Wet Mix</span>
                    <span className="text-xs font-mono text-amber-400">{params.mix}%</span>
                  </div>
                  <input 
                    type="range" 
                    min="0" 
                    max="100" 
                    value={params.mix} 
                    onChange={e => handleParamChange('mix', Number(e.target.value))}
                    className="w-full accent-amber-500 cursor-pointer"
                  />
                  <div className="flex justify-between text-[10px] text-zinc-500">
                    <span>100% Dry</span>
                    <span>50/50</span>
                    <span>100% Wet</span>
                  </div>
                </div>

              </div>

            </div>

            {/* Bottom Status bar */}
            <div className="mt-8 pt-4 border-t border-zinc-800 flex items-center justify-between text-xs text-zinc-500">
              <div className="flex items-center space-x-3">
                <span className="flex items-center space-x-1">
                  <span className="w-2 h-2 rounded-full bg-emerald-500 inline-block"></span>
                  <span>VST3 Host Connected</span>
                </span>
                <span>•</span>
                <span>Summoner Kit v8.0.6</span>
              </div>
              <div className="flex items-center space-x-4">
                <span>Sample Rate: 44.1 kHz</span>
                <span>Buffer: 512 smps</span>
              </div>
            </div>

          </div>
        </main>
      </div>
    </div>
  );
}

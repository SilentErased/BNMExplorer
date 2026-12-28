# Explorer windows

Open Windows or press Ctrl+K to find a view. Press F1 or select Help to see instructions for the current view. The arrow in the bottom bar switches to the previous view.

## Scene

Browse objects and components.

1. Read the hierarchy, then expand a scene or search loaded branches. Switch to Object Search to look beyond the expanded tree.
2. Select a GameObject and open its component in Inspector. Filter by field, property or method. Expand gives the component the whole window.

If the tree is empty, load a scene and choose Read hierarchy. Live refreshes loaded branches.

[Related reference](https://silenterased.github.io/BNMExplorer/#guide/inspection)

## Class

Browse assemblies and C# declarations.

1. Open Assemblies. Choose an assembly, namespace and class, or use Search to find a member by name.
2. Select the address next to a method for an ARM64 preview. Open Instances to find objects of this type.

A declaration can exist without a live instance. Check the assembly and namespace before switching to Instances.

[Related reference](https://silenterased.github.io/BNMExplorer/#ref/find_class)

## Instances

Find live objects of a class.

1. Choose a class in Assemblies. Filter the list by object name or address. Scroll to load more rows.
2. Select Open to inspect one instance. Highlight marks its bounds in the scene. Clear highlight removes the marker.

Refresh after changing scenes. An empty list can mean the class has no active objects.

[Related reference](https://silenterased.github.io/BNMExplorer/#ref/scene_get_objects)

## Members

Read fields and inspect a target.

1. Open an object from Instances, or select Pick instance. For a class member select Static and check the assembly, namespace and class.
2. Choose Inspect target. Check the declared type before editing a field. In the Scene inspector, Evaluate opens one form for all method arguments.

If you changed scenes, pick the object again. Its previous address may no longer be valid.

[Related reference](https://silenterased.github.io/BNMExplorer/#ref/get_set_field)

## Scanner

Compare field values across frames.

1. Choose Exact value, enter a known number and select First scan. The result list shows matching fields on active scripts.
2. Change the value in your scene. Choose Changed or enter its new value and select Refine. This narrows the existing results.

Clear the text filter if you cannot see a match. First scan starts a fresh search. Stop interrupts the current scan.

[Related reference](https://silenterased.github.io/BNMExplorer/#ref/probe)

## Native

Read ARM64 instructions and method details.

1. Open a method from Class or choose Methods. Scroll to load more entries. Filter loaded rows only searches the entries already fetched.
2. Select a row and choose Actions. A right-click opens the same menu. On a wide screen drag the divider to adjust the registers pane.

On a phone use Back to CPU to close the details view. If the index is still loading, wait and retry.

[Related reference](https://silenterased.github.io/BNMExplorer/#ref/native-preview)

## Calls

Review recorded method calls.

1. Start with the call log. Filter by class, method, argument or thread. Turn Follow off to read an earlier event.
2. Latest per method reduces repeated events. Open Methods to see the current list. Export log saves the visible data.

For a missing entry, expand Filters, limits & diagnostics and choose Skipped methods. Check whether logging is paused.

[Related reference](https://silenterased.github.io/BNMExplorer/#ref/calls-reasons)

## Loops

Review repeating field updates.

1. Check the class, field, target and interval on each active row. Use the filter to isolate one target.
2. Choose Stop on one row to end that update. Refresh to confirm the row is gone. Stop all affects every listed loop, including filtered rows.

If the list is empty, check Lua > Tasks for scheduled Lua callbacks. Those have a separate lifetime.

[Related reference](https://silenterased.github.io/BNMExplorer/#ref/cancel)

## Freeze

Check blocked scene actions.

1. Open Scene and check the Freeze state. This page lists attempts that Freeze intercepted while active.
2. Filter by caller, action or target. Clear removes the recorded history. It does not resume a game held at startup.

If the game is waiting at launch, use Manager and choose Resume now.

[Related reference](https://silenterased.github.io/BNMExplorer/#guide/limits)

## Lua

Edit files, run scripts and read output.

1. Open Files and choose a workspace file. Use the file toolbar to create a script or upload an asset. On narrow screens the Files button toggles the list.
2. Run executes the open script. Inspect Output below the editor. Use Tasks for scheduled callbacks and Autorun to review the saved launch script.

Save edits before resetting the Lua state. Export ZIP downloads the workspace. Save on device stores a separate copy on the device.

[Related reference](https://silenterased.github.io/BNMExplorer/#guide/start)

## Signal

View the camera stream and input status.

1. Start one camera example from Lua on the Unity main thread. Return to Signal and check the status above the image.
2. Use Free mouse for normal pointer movement. On a desktop, Centered mouse and Lock mouse send relative movement. Escape releases the pointer.

If the stream stays blank, confirm that the selected camera is enabled and check camera_status in Lua.

[Related reference](https://silenterased.github.io/BNMExplorer/#ref/signal_overview)

## Manager

Manage startup and automatic scripts.

1. Review the current startup state. Resume now releases a launch hold. Freeze on next launch applies to the next start.
2. Set a finite timeout in seconds. Zero leaves the hold without a timeout. Check the workspace file path before enabling automatic Lua execution.

Test run now executes the configured file. Read the output before restarting the app.

[Related reference](https://silenterased.github.io/BNMExplorer/#guide/runtime)

## Game Info

Check Unity, Lua and runtime versions.

1. Read the Unity version, LuaBNM build and IL2CPP variant from the connected app. Refresh after restarting it.
2. Filter renamed methods by their original or runtime names. The two columns show how a method name changed in this build.

An empty mapping means this build supplied no name map. It does not mean the assembly is empty.

[Related reference](https://silenterased.github.io/BNMExplorer/#ref/dev_info)

## Settings

Adjust text, icons and highlights.

1. Change the interface font and size in Appearance. Check the sample before returning to a dense view such as Class.
2. Set the start and end colors, opacity and width for highlights. Choose Apply to update the visible lines.

Each section has its own Restore defaults button. If browser storage is unavailable, preferences last for this session.

[Related reference](https://silenterased.github.io/BNMExplorer/#ref/highlight)

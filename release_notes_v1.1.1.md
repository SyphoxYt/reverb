# Reverb v1.1.1

## Label handling & custom image labels

- Restored v1.0.7 label creation, positioning, and settings layout so all label options and font settings remain available.
- Fixed custom image labels not appearing on screen by rendering rectangular images directly without `CCClippingNode` and falling back to direct sprite rendering when the OpenGL context has no stencil buffer.
- Guarded image labels against event-driven font updates resetting their layout bounds, and applied initial tint and opacity immediately when loading an image.
- Added **Choose Image** and **Corner Radius** controls for image labels inside the ImGui label editor in addition to the Cocos label popup.
- Capped label-editor popup dimensions before layout and enabled vertical scrolling, keeping every tab and action available on shorter screens.
- Repositioned the actual Start Pos warning text node below the Deaths row.
- Kept recursive file enumeration out of per-frame menu drawing; replay files refresh only when the picker opens.
- Removed per-frame hash-map insert/erase churn while checking closed module-settings popups.
- Restricted Shadow Mode decoration hiding to objects Geometry Dash identifies as decorations, preserving spikes and other gameplay hazards.
- Avoided Shadow Mode's duplicate full-level sprite-tree pass immediately after level setup.
- Animated every Reverb Life close route (close button, Escape, X, and Ctrl+N) with the dashboard's existing exit transition.
- Removed the synchronous data reload that ran on every Life open/toggle; startup loading, file watching, and explicit refresh actions still update the dashboard.
- Restored full-resolution Reverb Life rendering and cleared its transparent target on redraw to avoid stale black bars.
- Added fenced, asynchronous pixel-buffer readback where the OpenGL driver supports it, with a compatibility fallback for full-resolution output.
- Cached unchanged ImGui style inputs so theme styling is reapplied only when the palette, scale, or layout metrics change.
- Set Reverb Life's in-game backdrop blur to off by default for new installs; existing saved blur preferences are preserved.
- Batched Reverb Life gameplay-time bookkeeping to 10 Hz while preserving accumulated playtime, instead of locking and reading the clock on every gameplay frame.
- Updated the Reverb tab version label, Reverb Life metadata, README, About, and changelog to **v1.1.1**.

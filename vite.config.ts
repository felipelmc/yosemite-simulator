import { defineConfig } from 'vite'

export default defineConfig({
  // The standalone edition can live beside the source, but isn't an entry point for Vite.
  optimizeDeps: { entries: ['index.html'] },
})

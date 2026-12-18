//========= Copyright Valve Corporation, All rights reserved. ============//
//
// PUNT shader shards: the shader sources PUNT ships as shaders/shards/<name>_<ps|vs><ver>.sshard
// in the PLATFORM path instead of compiled .vcs files. Each one is HLSL (includes already inlined)
// encrypted with AES-256-CTR; PUNT's shaderapidx9 compiles a combo the first time it is used and
// keeps the bytecode in shadershards.cache. This is the same scheme, reconstructed from the 2023
// PUNT shaderapidx9.dll (CShaderShardMgr). Shaders with a .vcs never get here unless a shard for
// them is mounted, so Portal 2 (which mounts none) is unaffected.
//
//=====================================================================================//

#ifndef SHADERSHARDS_H
#define SHADERSHARDS_H

#ifdef _WIN32
#pragma once
#endif

#include "tier1/utlvector.h"

struct ShaderComboSemantics_t;

namespace ShaderShards
{
	// Is there a shard for this shader (vcs name, e.g. "lightmappedgeneric_ps30")?
	bool Exists( const char *pShaderName, bool bVertexShader );

	// Is there a flattened source of this tree's shaders (shaders/src/<family>.fxc, tools/flatten_shader_sources.py)?
	// Used only for combos a shipped .vcs file is missing.
	bool SourceExists( const char *pShaderName, bool bVertexShader );

	// Number of dynamic combos the semantics describe.
	int NumDynamicCombos( const ShaderComboSemantics_t *pSemantics );

	// Compiles one combo (nStaticIndex already includes the dynamic combo count, as the
	// generated .inc files compute it) into D3D bytecode, from the cache when possible.
	bool Compile( const char *pShaderName, bool bVertexShader, const ShaderComboSemantics_t *pSemantics,
		int nStaticIndex, int nDynamicIndex, CUtlVector< uint8 > &byteCode, bool bPlainSource = false );

	// Queues the dynamic combos this static combo will most likely use for compiling on worker
	// threads (called when a material's shaders are created, i.e. while a level loads).
	void Prefetch( const char *pShaderName, bool bVertexShader, const ShaderComboSemantics_t *pSemantics,
		int nStaticIndex, bool bPlainSource = false, bool bBakedLightingOnly = false );

	// Waits for the prefetched combos a level load needs (the rest keep compiling in the background).
	void FinishPending();

	// Stops the workers, writes nothing more and frees the decrypted sources.
	void Shutdown();
}

#endif // SHADERSHARDS_H

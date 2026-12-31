/**
 * @file genesis_tcm.h
 * @brief Placement hints for the private Musashi build and shared renderer.
 */
#pragma once
#define GENESIS_HOT __attribute__((section(".itcm")))
#define GENESIS_LOCAL __attribute__((section(".dtcm")))

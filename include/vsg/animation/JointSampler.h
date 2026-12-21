#pragma once

/* <editor-fold desc="MIT License">

Copyright(c) 2024 Robert Osfield

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

</editor-fold> */

#include <vsg/animation/Animation.h>
#include <vsg/animation/Joint.h>

namespace vsg
{

    /// Animation sampler for accumulating vsg::Joint hierarchies and assigned accumulated transform matrices to joinMatrices array passed to GPU
    class VSG_DECLSPEC JointSampler : public Inherit<AnimationSampler, JointSampler>
    {
    public:
        JointSampler();
        JointSampler(const JointSampler& rhs, const CopyOp& copyop = {});

        /// jointMatrices that are filled in by the JointSampler::update() and passed to the GPU for skinning
        ref_ptr<mat4Array> jointMatrices;

        /// vector of offset matrices multiplied by Joint transforms to provide the final jointMatrices values.
        std::vector<dmat4> offsetMatrices;

        /// map of Joint::index to index into the jointMatrices & offsetMatrices
        std::map<unsigned int, unsigned int> jointMap;

        /// parental path to the subgraph node that needs to be included when accumulating transforms for final jointMatrices values
        std::vector<ref_ptr<Node>> nodePath;

        /// subgraph that contains the Joints that need to be traversed to accumulate the joint transforms for final jointMatrices values
        ref_ptr<Node> subgraph;

        /// update the jointMatrices by traversing the subgraph node.
        void update(double time) override;

        /// maxTime() isn't relevant to JointSampler so just return 0.0
        double maxTime() const { return 0.0; }

    public:
        ref_ptr<Object> clone(const CopyOp& copyop = {}) const override { return JointSampler::create(*this, copyop); }
        int compare(const Object& rhs) const override;

        void read(Input& input) override;
        void write(Output& output) const override;

        void apply(Node& node) override;
        void apply(Transform& transform) override;
        void apply(MatrixTransform& mt) override;
        void apply(Joint& joint) override;

        std::vector<dmat4> _matrixStack;
    };
    VSG_type_name(vsg::JointSampler);

} // namespace vsg
